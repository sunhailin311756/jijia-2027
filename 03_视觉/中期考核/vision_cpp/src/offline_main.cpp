// 离线入口：读一张图 → 灯条检测 → 找待激活靶 → PnP 位姿 → 瞄准转角 → 输出标注图
//
// 用法：
//   ./detect_pose <图片.png> [--yaw 度] [--pitch 度] [--out out.png] [--team blue] [--json]
//
// 对接队友的题 1 识别结果（外部检测输入）：
//   ./detect_pose <图片.png> --bars "u1,v1;u2,v2;u3,v3;u4,v4" [--yaw 度] [--pitch 度] [--json]
//   —— 跳过内置检测，直接用给定的 4 个灯条中心（顺序任意）解位姿与转角。
//   —— 用来验证"任务1识别 → 题3/4 位姿/打靶"的接口是否对得上。
//
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "config.hpp"
#include "geometry.hpp"
#include "pose_solve.hpp"
#include "rune_detect.hpp"

namespace {

void print_usage(const char* prog) {
    std::printf(
        "用法: %s <图片.png> [--yaw 度] [--pitch 度] [--out out.png] [--team blue|red] [--json]\n"
        "      %s <图片.png> --bars \"u1,v1;u2,v2;u3,v3;u4,v4\" [--yaw 度] [--pitch 度] [--json]\n"
        "    --bars  外部检测输入：4 根灯条中心的像素坐标（顺序任意），跳过内置检测\n",
        prog, prog);
}

// 解析 "u1,v1;u2,v2;u3,v3;u4,v4" -> 4 个点；失败返回 false
bool parse_bars(const std::string& s, std::array<cv::Point2f, 4>& out) {
    std::vector<cv::Point2f> pts;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t semi = s.find(';', pos);
        std::string item = (semi == std::string::npos) ? s.substr(pos) : s.substr(pos, semi - pos);
        if (!item.empty()) {
            size_t comma = item.find(',');
            if (comma == std::string::npos) return false;
            try {
                float u = std::stof(item.substr(0, comma));
                float v = std::stof(item.substr(comma + 1));
                pts.emplace_back(u, v);
            } catch (...) {
                return false;
            }
        }
        if (semi == std::string::npos) break;
        pos = semi + 1;
    }
    if (pts.size() != 4) return false;
    for (int i = 0; i < 4; ++i) out[i] = pts[i];
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    std::string img_path = argv[1];
    std::string out_path;
    std::string team = "blue";
    std::string bars_arg;
    double yaw_deg = 0.0, pitch_deg = 0.0;
    bool json = false;

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) out_path = argv[++i];
        else if (a == "--yaw" && i + 1 < argc) yaw_deg = std::atof(argv[++i]);
        else if (a == "--pitch" && i + 1 < argc) pitch_deg = std::atof(argv[++i]);
        else if (a == "--team" && i + 1 < argc) team = argv[++i];
        else if (a == "--bars" && i + 1 < argc) bars_arg = argv[++i];
        else if (a == "--json") json = true;
        else if (a == "-h" || a == "--help") { print_usage(argv[0]); return 0; }
    }

    cv::Mat bgr = cv::imread(img_path, cv::IMREAD_COLOR);
    if (bgr.empty()) {
        std::fprintf(stderr, "错误：读不到图片 %s\n", img_path.c_str());
        return 1;
    }

    DetectionConfig cfg;
    cfg.team = team;
    const bool blue = (team != "red");

    // 外部检测输入（队友题 1 的输出）：直接给定 4 个灯条中心
    bool using_external = false;
    std::array<cv::Point2f, 4> ext_pts;
    if (!bars_arg.empty()) {
        if (!parse_bars(bars_arg, ext_pts)) {
            std::fprintf(stderr,
                         "错误：--bars 格式不对，应为 \"u1,v1;u2,v2;u3,v3;u4,v4\"（4 个像素点）\n");
            return 1;
        }
        using_external = true;
    }

    std::vector<LightBar> bars;
    std::vector<PendingTarget> targets;
    if (!using_external) {
        bars = detect_bars(bgr, cfg);
        targets = find_pending_targets(bars, cfg);
    }

    cv::Mat vis = bgr.clone();
    draw_bars(vis, bars);
    // ===== 题1三态标注 =====
    std::vector<ActiveTarget> actives;
    if (!using_external) {
        actives = find_active_targets(bars, targets, cfg);
        for (const auto& a : actives) {
            draw_active(vis, a, "ACTIVATED");
        }
        if (targets.empty() && actives.empty()) {
            draw_unactivated_hint(vis);
        }
    }
    // 统一的 4 点来源：外部输入 或 内置检测结果
    bool have_target = false;
    cv::Point2f center;
    std::array<cv::Point2f, 4> pts;
    if (using_external) {
        have_target = true;
        pts = ext_pts;
        cv::Point2f c(0, 0);
        for (const auto& p : pts) c += p;
        center = c * 0.25f;
        PendingTarget t;
        for (int i = 0; i < 4; ++i) t.bars[i].center = pts[i];
        t.center = center;
        draw_pending(vis, t, "PENDING (external)");
    } else if (!targets.empty()) {
        have_target = true;
        const PendingTarget& t = targets.front();
        draw_pending(vis, t, "PENDING");
        center = t.center;
        for (int i = 0; i < 4; ++i) pts[i] = t.bars[i].center;
    }

    if (have_target) {
        cv::Mat K = (cv::Mat_<double>(3, 3) << CAM_FX, 0, CAM_CX,
                                                0, CAM_FY, CAM_CY,
                                                0, 0, 1);
        cv::Mat dist = cv::Mat::zeros(5, 1, CV_64F);

        double yaw = geo::deg2rad(yaw_deg);
        double pitch = geo::deg2rad(pitch_deg);
        cv::Vec3d up_cam = up_cam_from_pitch(pitch);

        PoseResult pose = solve_target_pose(pts, K, dist, up_cam);
        AimResult aim = compute_aim(pose, yaw, pitch, blue, geo::BALL_SPEED);

        if (pose.ok) {
            char buf[256];
            std::snprintf(buf, sizeof(buf), "d=%.3fm yaw=%.2f pitch=%.2f",
                          pose.distance,
                          geo::rad2deg(aim.yaw), geo::rad2deg(aim.pitch));
            cv::putText(vis, buf, cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 0.7,
                        cv::Scalar(0, 0, 255), 2, cv::LINE_AA);
            std::snprintf(buf, sizeof(buf), "dYaw=%.2f dPitch=%.2f reproj=%.2fpx",
                          geo::rad2deg(aim.d_yaw), geo::rad2deg(aim.d_pitch), pose.reproj);
            cv::putText(vis, buf, cv::Point(20, 70), cv::FONT_HERSHEY_SIMPLEX, 0.7,
                        cv::Scalar(0, 0, 255), 2, cv::LINE_AA);
        }

        if (json) {
            std::printf(
                "{\"ok\":%s,\"team\":\"%s\",\"external\":%s,\"bars\":%zu,\"candidates\":%zu,"
                "\"center_px\":[%.2f,%.2f],\"tvec\":[%.4f,%.4f,%.4f],"
                "\"rvec\":[%.5f,%.5f,%.5f],\"distance\":%.4f,\"reproj\":%.4f,"
                "\"target_world\":[%.4f,%.4f,%.4f],"
                "\"yaw\":%.5f,\"pitch\":%.5f,\"d_yaw\":%.5f,\"d_pitch\":%.5f}\n",
                pose.ok ? "true" : "false", team.c_str(),
                using_external ? "true" : "false", bars.size(), targets.size(),
                center.x, center.y,
                pose.tvec[0], pose.tvec[1], pose.tvec[2],
                pose.rvec[0], pose.rvec[1], pose.rvec[2],
                pose.distance, pose.reproj,
                aim.target_world[0], aim.target_world[1], aim.target_world[2],
                aim.yaw, aim.pitch, aim.d_yaw, aim.d_pitch);
        } else {
            std::printf("%s\n", using_external ? "输入来源: 外部检测 (--bars)" : "输入来源: 内置检测");
            if (!using_external) {
                std::printf("灯条数: %zu   待激活候选: %zu\n", bars.size(), targets.size());
                        std::printf("已激活候选: %zu\n", actives.size());
                for (size_t i = 0; i < bars.size(); ++i) {
                    std::printf("  灯条%zu: (%.1f, %.1f) 面积=%.0f 长宽比=%.2f\n", i,
                                bars[i].center.x, bars[i].center.y, bars[i].area, bars[i].aspect);
                }
            }
            std::printf("靶心(像素): (%.2f, %.2f)\n", center.x, center.y);
            if (pose.ok) {
                std::printf("rvec: (%.5f, %.5f, %.5f)\n", pose.rvec[0], pose.rvec[1], pose.rvec[2]);
                std::printf("tvec: (%.4f, %.4f, %.4f) m\n", pose.tvec[0], pose.tvec[1], pose.tvec[2]);
                std::printf("距离: %.4f m   重投影误差: %.3f px\n", pose.distance, pose.reproj);
                std::printf("目标世界坐标: (%.4f, %.4f, %.4f)\n",
                            aim.target_world[0], aim.target_world[1], aim.target_world[2]);
                std::printf("期望云台角: yaw=%.3f° pitch=%.3f°\n",
                            geo::rad2deg(aim.yaw), geo::rad2deg(aim.pitch));
                std::printf("相对当前转角: dYaw=%.3f° dPitch=%.3f°\n",
                            geo::rad2deg(aim.d_yaw), geo::rad2deg(aim.d_pitch));
            } else {
                std::printf("位姿解算失败\n");
            }
        }
    } else {
        if (json) {
            std::printf("{\"ok\":false,\"team\":\"%s\",\"external\":false,\"bars\":%zu,\"candidates\":0}\n",
                        team.c_str(), bars.size());
        } else {
            std::printf("灯条数: %zu   未找到 4 灯条组成的待激活靶\n", bars.size());
            for (size_t i = 0; i < bars.size(); ++i) {
                std::printf("  灯条%zu: (%.1f, %.1f) 面积=%.0f 长宽比=%.2f 长边=%.1f\n", i,
                            bars[i].center.x, bars[i].center.y, bars[i].area,
                            bars[i].aspect, bars[i].len_px);
            }
        }
    }

    if (!out_path.empty()) {
        cv::imwrite(out_path, vis);
        if (!json) std::printf("标注图已保存: %s\n", out_path.c_str());
    }
    return 0;
}
