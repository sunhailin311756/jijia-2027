// 题 4 自瞄节点：相机 → 待激活靶检测 → PnP → 弹道 → 云台/开火
//
//   * 订阅 /camera/image_raw（Best-Effort，相机流）
//   * 订阅 /gimbal_to_vision（云台实测角 + 弹速）
//   * 发布 /vision_to_gimbal（mode: 0 不控 / 1 转不开火 / 2 转+开火）
//
// 红线：本节点**不订阅** /rune/state（裁判真值），全部靠相机识别。
//
// 参数：
//   team             blue / red
//   fire             true 是否允许开火
//   publish_rate     50   指令发布频率 Hz
//   tol_yaw          0.012 rad 对准容差
//   tol_pitch        0.012
//   settle_frames    2    连续对准几帧才开火
//   lead             true 旋转靶提前量
//   search_pitch_deg 15   丢目标时抬到该俯仰找靶
//   verbose          false
//
// 节点同时把关键日志打到 stdout，方便录像时核对。

#include <cmath>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>

#include <robomini_interfaces/msg/gimbal_to_vision.hpp>
#include <robomini_interfaces/msg/score_board.hpp>
#include <robomini_interfaces/msg/vision_to_gimbal.hpp>

#include "config.hpp"
#include "geometry.hpp"
#include "pose_solve.hpp"
#include "rune_detect.hpp"

namespace {

constexpr double RUNE_AXIS_Y = -0.116;
constexpr double RUNE_AXIS_Z = 0.928;
constexpr double RUNE_R = 0.350;

cv::Mat to_bgr(const sensor_msgs::msg::Image& m) {
    cv::Mat raw(static_cast<int>(m.height), static_cast<int>(m.width), CV_8UC3,
                const_cast<uint8_t*>(m.data.data()), static_cast<size_t>(m.step));
    cv::Mat bgr;
    if (m.encoding == "rgb8") {
        cv::cvtColor(raw, bgr, cv::COLOR_RGB2BGR);
    } else if (m.encoding == "bgr8") {
        bgr = raw.clone();
    } else {
        bgr = raw.clone();
    }
    return bgr;
}

// 待激活靶角度跟踪 + 角速度估计（用于旋转靶提前量）
struct ThetaTracker {
    struct Sample { double t; double th; };
    std::deque<Sample> hist;
    bool has = false;
    double last_th = 0.0;
    double omega = 0.0;

    void reset() { hist.clear(); has = false; omega = 0.0; }

    // t 秒、theta 弧度（未解缠历史保存）
    void update(double t, double theta) {
        if (has && std::fabs(geo::wrap_pi(theta - last_th)) > 0.9) {
            reset();   // 待激活靶切换了
        }
        double th_unwrapped = theta;
        if (!hist.empty()) {
            th_unwrapped = hist.back().th + geo::wrap_pi(theta - hist.back().th);
        }
        hist.push_back({t, th_unwrapped});
        while (hist.size() > 2 && t - hist.front().t > 0.7) hist.pop_front();
        last_th = theta;
        has = true;

        if (hist.size() >= 3 && hist.back().t - hist.front().t >= 0.12) {
            double st = 0, sth = 0, stt = 0, stth = 0;
            const double n = static_cast<double>(hist.size());
            for (const auto& s : hist) {
                st += s.t; sth += s.th; stt += s.t * s.t; stth += s.t * s.th;
            }
            double den = n * stt - st * st;
            if (std::fabs(den) > 1e-9) {
                omega = (n * stth - st * sth) / den;
            }
        }
    }

    double predict(double t_flight) const {
        if (hist.empty()) return 0.0;
        return hist.back().th + omega * t_flight;
    }
};

}  // namespace

class AimbotNode : public rclcpp::Node {
public:
    AimbotNode() : Node("aimbot_node") {
        team_ = declare_parameter("team", std::string("blue"));
        fire_ = declare_parameter("fire", true);
        publish_rate_ = declare_parameter("publish_rate", 50.0);
        tol_yaw_ = declare_parameter("tol_yaw", 0.020);
        tol_pitch_ = declare_parameter("tol_pitch", 0.020);
        settle_frames_ = declare_parameter("settle_frames", 2);
        lead_ = declare_parameter("lead", true);
        search_pitch_ = geo::deg2rad(declare_parameter("search_pitch_deg", 15.0));
        verbose_ = declare_parameter("verbose", false);
        video_out_ = declare_parameter("video_out", std::string(""));
        video_every_ = declare_parameter("video_every", 5);
        frame_dir_ = declare_parameter("frame_dir", std::string(""));
        lead_extra_ = declare_parameter("lead_extra", 0.0);
        cfg_.team = team_;
        blue_ = (team_ != "red");

        rclcpp::QoS cam_qos(rclcpp::KeepLast(1));
        cam_qos.best_effort();
        cam_qos.durability_volatile();

        cam_sub_ = create_subscription<sensor_msgs::msg::Image>(
            "/camera/image_raw", cam_qos,
            [this](sensor_msgs::msg::Image::ConstSharedPtr m) { on_image(*m); });

        gim_sub_ = create_subscription<robomini_interfaces::msg::GimbalToVision>(
            "/gimbal_to_vision", 50,
            [this](robomini_interfaces::msg::GimbalToVision::ConstSharedPtr m) {
                on_gimbal(*m);
            });

        cmd_pub_ = create_publisher<robomini_interfaces::msg::VisionToGimbal>(
            "/vision_to_gimbal", 10);

        // 记分板仅用于录像叠加显示，不参与控制
        score_sub_ = create_subscription<robomini_interfaces::msg::ScoreBoard>(
            "/score", 10,
            [this](robomini_interfaces::msg::ScoreBoard::ConstSharedPtr m) {
                std::lock_guard<std::mutex> lk(score_mtx_);
                score_ = *m;
                has_score_ = true;
            });

        timer_ = create_wall_timer(
            std::chrono::duration<double>(1.0 / publish_rate_),
            [this]() { on_timer(); });

        RCLCPP_INFO(get_logger(),
                    "aimbot_node 启动: team=%s fire=%d rate=%.0fHz tol=(%.3f,%.3f) "
                    "settle=%d lead=%d search_pitch=%.1f°",
                    team_.c_str(), fire_ ? 1 : 0, publish_rate_, tol_yaw_, tol_pitch_,
                    settle_frames_, lead_ ? 1 : 0, geo::rad2deg(search_pitch_));
    }

private:
    void on_gimbal(const robomini_interfaces::msg::GimbalToVision& m) {
        std::lock_guard<std::mutex> lk(mtx_);
        gim_ = m;
        has_gim_ = true;
    }

    void on_image(const sensor_msgs::msg::Image& m) {
        cv::Mat bgr = to_bgr(m);
        auto bars = detect_bars(bgr, cfg_);
        auto targets = find_pending_targets(bars, cfg_);

        cv::Mat vis = bgr.clone();
        draw_bars(vis, bars);

        robomini_interfaces::msg::GimbalToVision gim;
        bool has_gim;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            gim = gim_;
            has_gim = has_gim_;
        }
        if (!has_gim) { record(vis); return; }

        if (targets.empty()) {
            lost_since_ = (lost_since_ < 0.0) ? steady_now() : lost_since_;
            // 没找到待激活靶 → 抬到搜索俯仰，保证 5 靶都在视野里
            lost_frames_++;
            if (lost_frames_ > 3 || !have_target_) {
                robomini_interfaces::msg::VisionToGimbal cmd;
                cmd.mode = 1;
                cmd.yaw = 0.0;
                cmd.pitch = search_pitch_;
                std::lock_guard<std::mutex> lk(mtx_);
                cmd_ = cmd;
                has_cmd_ = true;
            }
            if (verbose_) {
                RCLCPP_INFO_THROTTLE(get_logger(), *get_clock(), 1000,
                                     "未找到待激活靶（灯条=%zu）", bars.size());
            }
            have_target_ = false;
            aligned_ = 0;
            cv::putText(vis, "SEARCH: no pending target", cv::Point(20, 40),
                        cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 200, 255), 2, cv::LINE_AA);
            record(vis);
            return;
        }

        lost_since_ = -1.0;
        lost_frames_ = 0;
        have_target_ = true;

        const PendingTarget& t = targets.front();
        cv::Mat K = (cv::Mat_<double>(3, 3) << CAM_FX, 0, CAM_CX,
                                                0, CAM_FY, CAM_CY,
                                                0, 0, 1);
        cv::Mat dist = cv::Mat::zeros(5, 1, CV_64F);
        std::array<cv::Point2f, 4> pts;
        for (int i = 0; i < 4; ++i) pts[i] = t.bars[i].center;

        double cur_yaw = gim.yaw;
        double cur_pitch = gim.pitch;
        cv::Vec3d up_cam = up_cam_from_pitch(cur_pitch);
        PoseResult pose = solve_target_pose(pts, K, dist, up_cam);
        if (!pose.ok) {
            if (verbose_) {
                RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), 1000, "PnP 失败");
            }
            record(vis);
            return;
        }

        // 目标世界坐标 → 绕轴心极角
        cv::Vec3d world = geo::cam_to_world(pose.tvec, cur_yaw, cur_pitch, blue_);
        double theta = std::atan2(world[2] - RUNE_AXIS_Z, world[0]);

        // 时间基准：优先用图像时间戳（仿真时间），没有就用墙钟
        double t_sec = static_cast<double>(m.header.stamp.sec) +
                       static_cast<double>(m.header.stamp.nanosec) * 1e-9;
        if (t_sec < 1e-6) t_sec = steady_now();

        double dt_flight = cv::norm(pose.tvec) / std::max(1.0, gim.bullet_speed) + lead_extra_;
        tracker_.update(t_sec, theta);

        double theta_aim = theta;
        if (lead_ && std::fabs(tracker_.omega) > 0.02) {
            theta_aim = geo::wrap_pi(tracker_.predict(dt_flight));
        }

        // 目标瞄准点（若加了提前量，用极角重新算世界坐标）
        cv::Vec3d aim_world = world;
        if (lead_ && std::fabs(tracker_.omega) > 0.02) {
            aim_world = cv::Vec3d(RUNE_R * std::cos(theta_aim),
                                  RUNE_AXIS_Y,
                                  RUNE_AXIS_Z + RUNE_R * std::sin(theta_aim));
        }

        // 期望云台角（枪口随云台动 → 迭代）
        double yaw = cur_yaw, pitch = cur_pitch;
        for (int i = 0; i < 4; ++i) {
            cv::Vec3d muzzle = geo::muzzle_world(yaw, pitch, blue_);
            geo::solve_ballistic(muzzle, aim_world, gim.bullet_speed, blue_, yaw, pitch);
        }

        double e_yaw = geo::wrap_pi(yaw - cur_yaw);
        double e_pitch = pitch - cur_pitch;
        bool aligned = (std::fabs(e_yaw) < tol_yaw_) && (std::fabs(e_pitch) < tol_pitch_);
        aligned_ = aligned ? (aligned_ + 1) : 0;
        bool fire = fire_ && aligned_ >= settle_frames_;

        // 速度前馈：目标角速度 → 期望云台角速度（插件伺服律里直接加 v_ff）
        double yaw_vel = 0.0, pitch_vel = 0.0;
        if (lead_ && std::fabs(tracker_.omega) > 0.02) {
            constexpr double kDt = 0.01;   // 数值求导步长（s）
            double th2 = geo::wrap_pi(theta_aim + tracker_.omega * kDt);
            cv::Vec3d w2(RUNE_R * std::cos(th2), RUNE_AXIS_Y,
                         RUNE_AXIS_Z + RUNE_R * std::sin(th2));
            double y2 = yaw, p2 = pitch;
            for (int i = 0; i < 4; ++i) {
                cv::Vec3d m2 = geo::muzzle_world(y2, p2, blue_);
                geo::solve_ballistic(m2, w2, gim.bullet_speed, blue_, y2, p2);
            }
            yaw_vel = geo::wrap_pi(y2 - yaw) / kDt;
            pitch_vel = (p2 - pitch) / kDt;
        }

        robomini_interfaces::msg::VisionToGimbal cmd;
        cmd.mode = fire ? 2 : 1;
        cmd.yaw = yaw;
        cmd.pitch = pitch;
        cmd.yaw_vel = yaw_vel;
        cmd.pitch_vel = pitch_vel;
        cmd.yaw_acc = cmd.pitch_acc = 0.0;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            cmd_ = cmd;
            has_cmd_ = true;
        }

        if (verbose_) {
            RCLCPP_INFO_THROTTLE(get_logger(), *get_clock(), 1000,
                                 "θ=%+.1f° ω=%+.2f θaim=%+.1f° err=(%+.3f,%+.3f) %s d=%.2fm",
                                 geo::rad2deg(theta), tracker_.omega,
                                 geo::rad2deg(theta_aim),
                                 geo::rad2deg(e_yaw), geo::rad2deg(e_pitch),
                                 fire ? "FIRE" : "aim ", dt_flight * gim.bullet_speed);
        }

        // 录像叠加
        draw_pending(vis, t, "PENDING");
        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      "dYaw=%+.2f dPitch=%+.2f  dist=%.2fm  w=%+.2f  %s",
                      geo::rad2deg(e_yaw), geo::rad2deg(e_pitch), pose.distance,
                      tracker_.omega, fire ? "FIRE" : "AIM");
        cv::putText(vis, buf, cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 0.7,
                    fire ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
        record(vis);
    }

    // 录像：叠加记分板 + 写帧
    void record(cv::Mat& vis) {
        {
            std::lock_guard<std::mutex> lk(score_mtx_);
            if (has_score_) {
                char b[256];
                std::snprintf(b, sizeof(b),
                              "FIX %d  RND %d  SMALL %d  BIG %d  |  score %d  balls %u",
                              score_.mode_hits[0], score_.mode_hits[1],
                              score_.mode_hits[2], score_.mode_hits[3],
                              score_.total, score_.balls_fired);
                cv::putText(vis, b, cv::Point(20, vis.rows - 18),
                            cv::FONT_HERSHEY_SIMPLEX, 0.65, cv::Scalar(0, 255, 0), 2,
                            cv::LINE_AA);
            }
        }
        if (!frame_dir_.empty()) {
            if (video_every_ <= 1 || (video_count_ % video_every_) == 0) {
                char name[512];
                std::snprintf(name, sizeof(name), "%s/frame_%05d.jpg",
                              frame_dir_.c_str(), video_count_);
                cv::imwrite(name, vis);
            }
            video_count_++;
            return;
        }
        if (video_out_.empty()) return;
        if (video_every_ > 1 && (video_count_++ % video_every_) != 0) return;
        if (!video_.isOpened()) {
            video_.open(video_out_, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), 10.0,
                        vis.size());
            if (!video_.isOpened()) {
                RCLCPP_ERROR(get_logger(), "无法打开录像文件: %s", video_out_.c_str());
                video_out_.clear();
                return;
            }
            RCLCPP_INFO(get_logger(), "开始录像: %s", video_out_.c_str());
        }
        video_.write(vis);
    }

    void on_timer() {
        robomini_interfaces::msg::VisionToGimbal cmd;
        bool has;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            cmd = cmd_;
            has = has_cmd_;
        }
        if (has) cmd_pub_->publish(cmd);
    }

    static double steady_now() {
        return std::chrono::duration<double>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }

    // 参数
    std::string team_;
    bool blue_ = true;
    bool fire_ = true;
    bool lead_ = true;
    bool verbose_ = false;
    double publish_rate_ = 50.0;
    double tol_yaw_ = 0.012, tol_pitch_ = 0.012;
    int settle_frames_ = 2;
    double search_pitch_ = 0.26;
    DetectionConfig cfg_;

    // 状态
    std::mutex mtx_;
    robomini_interfaces::msg::GimbalToVision gim_;
    bool has_gim_ = false;
    robomini_interfaces::msg::VisionToGimbal cmd_;
    bool has_cmd_ = false;
    ThetaTracker tracker_;
    int aligned_ = 0;
    bool have_target_ = false;
    int lost_frames_ = 0;
    double lost_since_ = -1.0;

    // 录像 / 记分板（仅用于叠加显示）
    std::string video_out_;
    cv::VideoWriter video_;
    std::string frame_dir_;
    double lead_extra_ = 0.0;
    int video_every_ = 5;
    int video_count_ = 0;
    std::mutex score_mtx_;
    robomini_interfaces::msg::ScoreBoard score_;
    bool has_score_ = false;

    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr cam_sub_;
    rclcpp::Subscription<robomini_interfaces::msg::GimbalToVision>::SharedPtr gim_sub_;
    rclcpp::Subscription<robomini_interfaces::msg::ScoreBoard>::SharedPtr score_sub_;
    rclcpp::Publisher<robomini_interfaces::msg::VisionToGimbal>::SharedPtr cmd_pub_;
    rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<AimbotNode>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
