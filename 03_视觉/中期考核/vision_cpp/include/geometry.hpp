#pragma once

#include <array>
#include <cmath>
#include <opencv2/core.hpp>

// ---------------------------------------------------------------------------
// 场地几何 + 坐标变换 + 弹道解算
// 数据来源：robomini_sim（MIT）的 geometry.py + energy_rune/model.sdf
// 坐标系：世界系右手系，Z 向上，单位 m / rad
// ---------------------------------------------------------------------------
namespace geo {

constexpr double PI = 3.14159265358979323846;
inline double deg2rad(double d) { return d * PI / 180.0; }
inline double rad2deg(double r) { return r * 180.0 / PI; }

// ---- 能量机关 / 靶面几何（从 energy_rune/model.sdf 提取）----
constexpr double TARGET_RADIUS = 0.350;   // 5 靶圆周半径
constexpr double AXIS_HEIGHT   = 0.928;   // 机关轴心高度
constexpr double PLATE_SIZE    = 0.195;   // 靶板 195×195×22 mm
constexpr double BAR_LEN  = 0.041;        // 灯条 41×10×20 mm
constexpr double BAR_W    = 0.010;
constexpr double BAR_THK  = 0.020;
constexpr double BAR_RING_R = 0.0475;     // 4 灯条中心到靶心的距离

// 4 根灯条中心在"靶坐标系"里的坐标（原点 = 靶板中心；y 为法向，-y 朝相机）
// 顺序：0=radial_inner, 1=radial_outer, 2=tangential_1, 3=tangential_2
inline const std::array<cv::Vec3d, 4>& bar_local() {
    static const std::array<cv::Vec3d, 4> v = {{
        { 0.024822, -0.007,  0.040499},   // 0 radial_inner
        {-0.024821, -0.007, -0.040499},   // 1 radial_outer
        { 0.040499, -0.007, -0.024822},   // 2 tangential_1
        {-0.040498, -0.007,  0.024821},   // 3 tangential_2
    }};
    return v;
}

// 这 4 个点在靶面 x-z 平面内按极角升序的编号顺序
inline const std::array<int, 4>& bar_cycle_asc() {
    static const std::array<int, 4> c = {1, 2, 0, 3};
    return c;
}

// ---- 发射架（蓝方）----
constexpr double LAUNCHER_X = 0.0;
constexpr double LAUNCHER_Y = -2.07;
constexpr double LAUNCHER_Z = 0.31;
// 相机 / 枪口在 pitch_link 系里的位置
constexpr double CAM_IN_PITCH_Y  = 0.036;
constexpr double CAM_IN_PITCH_Z  = 0.075;
constexpr double MUZZLE_IN_PITCH_Y = 0.095;
constexpr double BALL_SPEED = 12.0;   // m/s
constexpr double GRAVITY    = 9.81;

inline cv::Matx33d Rz(double a) {
    double c = std::cos(a), s = std::sin(a);
    return cv::Matx33d(c, -s, 0,
                       s,  c, 0,
                       0,  0, 1);
}
inline cv::Matx33d Rx(double a) {
    double c = std::cos(a), s = std::sin(a);
    return cv::Matx33d(1, 0, 0,
                       0, c, -s,
                       0, s,  c);
}
inline cv::Vec3d operator+(const cv::Vec3d& a, const cv::Vec3d& b) {
    return cv::Vec3d(a[0] + b[0], a[1] + b[1], a[2] + b[2]);
}

// 相机系 → pitch_link 系。
// 相机：OpenCV 约定 x右 y下 z前；装法：sensor 绕 Z 转 90°，
// 即 cam x = pitch +X, cam y = pitch -Z, cam z = pitch +Y
inline cv::Vec3d cam_to_pitch(const cv::Vec3d& v) {
    return cv::Vec3d(v[0], v[2], -v[1]);
}

// pitch_link 系 → 世界系（蓝方 base_yaw=0；红方 base_yaw=π 且 base=(0,+2.07,0.31)）
// 注意：pitch_link 原点在 base_link 上方 0.185m（yaw_link +0.04、pitch_joint +0.145）
inline cv::Vec3d pitch_to_world(const cv::Vec3d& p_pitch, double yaw, double pitch,
                                bool blue = true) {
    cv::Vec3d base = blue ? cv::Vec3d(LAUNCHER_X, LAUNCHER_Y, LAUNCHER_Z)
                          : cv::Vec3d(LAUNCHER_X, -LAUNCHER_Y, LAUNCHER_Z);
    double base_yaw = blue ? 0.0 : PI;
    cv::Vec3d pitch_origin(0.0, 0.0, 0.185);
    return base + Rz(base_yaw + yaw) * (pitch_origin + Rx(pitch) * p_pitch);
}

// 相机系点 → 世界系
inline cv::Vec3d cam_to_world(const cv::Vec3d& p_cam, double yaw, double pitch,
                              bool blue = true) {
    cv::Vec3d p_pitch = cam_to_pitch(p_cam) + cv::Vec3d(0.0, CAM_IN_PITCH_Y, CAM_IN_PITCH_Z);
    return pitch_to_world(p_pitch, yaw, pitch, blue);
}

// 枪口世界坐标（由当前 yaw/pitch 正运动学得到）
inline cv::Vec3d muzzle_world(double yaw, double pitch, bool blue = true) {
    return pitch_to_world(cv::Vec3d(0.0, MUZZLE_IN_PITCH_Y, 0.0), yaw, pitch, blue);
}

// 由枪口 / 目标世界坐标解算 (yaw, pitch)，含重力补偿（与仿真插件物理模型一致）
inline void solve_ballistic(const cv::Vec3d& muzzle, const cv::Vec3d& target,
                            double speed, bool blue,
                            double& yaw_out, double& pitch_out) {
    const double PITCH_MIN = deg2rad(-10.0);
    const double PITCH_MAX = deg2rad(45.0);
    double dx = target[0] - muzzle[0];
    double dy = target[1] - muzzle[1];
    double dz = target[2] - muzzle[2];
    double fx = 0.0, fy = blue ? 1.0 : -1.0;   // 本方初始朝向
    yaw_out = std::atan2(fx * dy - fy * dx, fx * dx + fy * dy);

    double horizontal = std::hypot(dx, dy);
    if (horizontal < 1e-6) {
        pitch_out = (dz > 0) ? PITCH_MAX : PITCH_MIN;
        return;
    }
    auto height_error = [&](double t) {
        double c = std::cos(t);
        return horizontal * std::tan(t)
             - 0.5 * GRAVITY * horizontal * horizontal / (speed * speed * c * c) - dz;
    };
    double lo = PITCH_MIN, hi = PITCH_MAX;
    if (height_error(lo) > 0.0) { pitch_out = lo; return; }
    if (height_error(hi) < 0.0) { pitch_out = hi; return; }
    for (int i = 0; i < 80; ++i) {
        double mid = 0.5 * (lo + hi);
        if (height_error(mid) < 0.0) lo = mid; else hi = mid;
    }
    pitch_out = 0.5 * (lo + hi);
}

inline double wrap_pi(double a) {
    return std::atan2(std::sin(a), std::cos(a));
}

}  // namespace geo
