#pragma once

#include <array>
#include <vector>

#include <opencv2/core.hpp>

#include "config.hpp"

// ---------------------------------------------------------------------------
// 灯条检测 + 4 灯条十字分组（只做"找待激活靶"的最小检测，题 3/4 用）
// ---------------------------------------------------------------------------
struct LightBar {
    cv::Point2f center;        // 灯条中心（像素）
    cv::RotatedRect rect;      // 最小外接旋转矩形
    double area = 0.0;         // 轮廓面积（像素）
    double aspect = 0.0;       // 长宽比（长边/短边）
    double len_px = 0.0;       // 长边长度（像素）
    double angle_deg = 0.0;    // 长轴方向（度，图像坐标）
};

// 一组 4 根灯条组成的"待激活靶"
struct PendingTarget {
    std::array<LightBar, 4> bars;
    cv::Point2f center;        // 4 灯条中心 = 靶心（像素）
    double square_fit = 1e9;   // 正方形拟合误差（越小越好）
};

// 检测所有灯条候选（含被排除的场地蓝线不会进来）
std::vector<LightBar> detect_bars(const cv::Mat& bgr, const DetectionConfig& cfg);

// 从灯条里找出"4 根成十字"的待激活靶（可能 0~N 个，正常 0 或 1 个）
std::vector<PendingTarget> find_pending_targets(const std::vector<LightBar>& bars,
                                                const DetectionConfig& cfg);

// 调试图：把所有灯条画出来（绿框）
void draw_bars(cv::Mat& img, const std::vector<LightBar>& bars);
// 调试图：把待激活靶画出来（粗框 + 中心 + 文字）
void draw_pending(cv::Mat& img, const PendingTarget& t, const std::string& label);

// ===== 题1三态扩展：已激活靶（径向两侧2根亮灯条） =====
struct ActiveTarget {
    std::array<LightBar, 2> bars;
    cv::Point2f center;
    double fit = 1e9;
};

std::vector<ActiveTarget> find_active_targets(
    const std::vector<LightBar>& bars,
    const std::vector<PendingTarget>& pendings,
    const DetectionConfig& cfg);

void draw_active(cv::Mat& img, const ActiveTarget& t, const std::string& label);
void draw_unactivated_hint(cv::Mat& img);
