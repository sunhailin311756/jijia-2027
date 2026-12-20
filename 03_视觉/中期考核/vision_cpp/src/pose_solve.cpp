#include "pose_solve.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <opencv2/calib3d.hpp>

#include "geometry.hpp"

namespace {

double reprojection_error(const std::vector<cv::Point3d>& obj,
                          const std::vector<cv::Point2f>& img,
                          const cv::Vec3d& rvec, const cv::Vec3d& tvec,
                          const cv::Mat& K, const cv::Mat& dist) {
    cv::Mat proj;   // N×2 CV_64F（用 Mat 避免 OutputArray 类型解析问题）
    cv::projectPoints(obj, rvec, tvec, K, dist, proj);
    double sum = 0.0;
    const int n = static_cast<int>(img.size());
    for (int i = 0; i < n; ++i) {
        double dx = proj.at<double>(i, 0) - img[i].x;
        double dy = proj.at<double>(i, 1) - img[i].y;
        sum += std::hypot(dx, dy);
    }
    return sum / std::max(1, n);
}

}  // namespace

PoseResult solve_target_pose(const std::array<cv::Point2f, 4>& img_pts,
                             const cv::Mat& K, const cv::Mat& dist,
                             const cv::Vec3d& up_cam) {
    PoseResult best;

    // 图像点按绕质心的极角排序（投影保持凸四边形的循环顺序）
    cv::Point2f c(0, 0);
    for (const auto& p : img_pts) c += p;
    c *= 0.25f;
    std::array<int, 4> ord = {0, 1, 2, 3};
    std::sort(ord.begin(), ord.end(), [&](int a, int b) {
        float aa = std::atan2(img_pts[a].y - c.y, img_pts[a].x - c.x);
        float ab = std::atan2(img_pts[b].y - c.y, img_pts[b].x - c.x);
        return aa < ab;
    });

    const auto& cyc = geo::bar_cycle_asc();      // 3D 循环顺序
    const auto& bl = geo::bar_local();

    cv::Vec3d z_axis(0.0, 0.0, 1.0);              // 相机前方
    double best_cost = 1e18;

    // 枚举正方形的 8 种对称对应（4 个循环移位 × 2 个方向）
    for (int dir : {1, -1}) {
        for (int shift = 0; shift < 4; ++shift) {
            std::vector<cv::Point3d> obj;
            std::vector<cv::Point2f> img;
            obj.reserve(4);
            img.reserve(4);
            for (int k = 0; k < 4; ++k) {
                int obj_idx = cyc[((shift + dir * k) % 4 + 4) % 4];
                obj.emplace_back(bl[obj_idx][0], bl[obj_idx][1], bl[obj_idx][2]);
                img.push_back(img_pts[ord[k]]);
            }

            std::vector<cv::Vec3d> rvecs, tvecs;
            try {
                cv::solvePnPGeneric(obj, img, K, dist, rvecs, tvecs, false,
                                    cv::SOLVEPNP_IPPE);
            } catch (const cv::Exception&) {
                continue;
            }

            for (size_t s = 0; s < rvecs.size(); ++s) {
                if (tvecs[s][2] <= 0.0) continue;     // 必须在相机前方
                cv::Matx33d R;
                cv::Rodrigues(rvecs[s], R);

                // 靶的 +Y 是"背面"方向，应指向远离相机的一侧，
                // 即与"相机→靶"向量 tvec 同向（斜视角下也成立）。
                cv::Vec3d normal = R * cv::Vec3d(0.0, 1.0, 0.0);
                cv::Vec3d dir = tvecs[s] / cv::norm(tvecs[s]);
                // 靶的 +Z（世界向上）应接近相机系里的 up（滚转≈0 时）
                cv::Vec3d up = R * cv::Vec3d(0.0, 0.0, 1.0);

                double cost = (1.0 - normal.dot(dir)) + (1.0 - up.dot(up_cam));
                double err = reprojection_error(obj, img, rvecs[s], tvecs[s], K, dist);
                cost += 0.05 * err;

                if (cost < best_cost) {
                    best_cost = cost;
                    best.ok = true;
                    best.rvec = rvecs[s];
                    best.tvec = tvecs[s];
                    best.R = R;
                    best.reproj = err;
                    best.distance = cv::norm(tvecs[s]);
                    best.score = cost;
                }
            }
        }
    }
    return best;
}

AimResult compute_aim(const PoseResult& pose, double cur_yaw, double cur_pitch,
                      bool blue, double ball_speed) {
    AimResult a;
    if (!pose.ok) return a;

    cv::Vec3d target_world = geo::cam_to_world(pose.tvec, cur_yaw, cur_pitch, blue);

    // 枪口随云台转动会移动：先按当前姿态的枪口解一次，再用解出的姿态
    // 重算枪口、迭代收敛（通常 2~3 次足够）
    double yaw = cur_yaw, pitch = cur_pitch;
    for (int i = 0; i < 4; ++i) {
        cv::Vec3d muzzle = geo::muzzle_world(yaw, pitch, blue);
        geo::solve_ballistic(muzzle, target_world, ball_speed, blue, yaw, pitch);
    }

    a.ok = true;
    a.target_world = target_world;
    a.yaw = yaw;
    a.pitch = pitch;
    a.d_yaw = geo::wrap_pi(yaw - cur_yaw);
    a.d_pitch = pitch - cur_pitch;
    a.distance = cv::norm(pose.tvec);
    return a;
}
