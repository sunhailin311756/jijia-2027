#pragma once

#include <array>

#include <opencv2/core.hpp>

// ---------------------------------------------------------------------------
// 待激活靶位姿解算（PnP）+ 枪管瞄准转角
// ---------------------------------------------------------------------------
struct PoseResult {
    bool ok = false;
    cv::Vec3d rvec{0, 0, 0};     // 靶 → 相机 旋转（Rodrigues）
    cv::Vec3d tvec{0, 0, 0};     // 靶心在相机系的位置（m）
    cv::Matx33d R;               // 旋转矩阵
    double reproj = 1e9;         // 重投影误差（像素）
    double distance = 0.0;       // 到靶心距离（m）
    double score = 1e9;          // 姿态打分（越小越好）
};

struct AimResult {
    bool ok = false;
    double yaw = 0.0;            // 期望云台 yaw（rad）
    double pitch = 0.0;          // 期望云台 pitch（rad）
    double d_yaw = 0.0;          // 相对当前朝向的转角（rad）
    double d_pitch = 0.0;
    double distance = 0.0;
    cv::Vec3d target_world{0, 0, 0};
};

// 由 4 个灯条中心（图像坐标）解算靶的位姿。
// up_cam：世界"上"方向在相机系里的表示（roll≈0 时 ≈ (0,-cos p, sin p)）
PoseResult solve_target_pose(const std::array<cv::Point2f, 4>& img_pts,
                             const cv::Mat& K, const cv::Mat& dist,
                             const cv::Vec3d& up_cam);

// 世界"上"在相机系里的方向（给定当前云台 pitch）
inline cv::Vec3d up_cam_from_pitch(double pitch) {
    return cv::Vec3d(0.0, -std::cos(pitch), std::sin(pitch));
}

// 由位姿 + 当前云台角 → 期望云台角 + 相对转角（含重力补偿）
AimResult compute_aim(const PoseResult& pose, double cur_yaw, double cur_pitch,
                      bool blue, double ball_speed);
