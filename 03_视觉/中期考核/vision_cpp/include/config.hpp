#pragma once

#include <string>

// ---------------------------------------------------------------------------
// 全局配置（改这里调参，别把魔数散落在算法里）
// ---------------------------------------------------------------------------
struct DetectionConfig {
    // 阵营：blue / red
    std::string team = "blue";

    // ---- HSV 阈值（OpenCV: H∈[0,179], S,V∈[0,255]）----
    // 蓝色：实测灯条 H∈[101,120]、S≥105、V≥151 → 取 [90,130]、S≥120、V≥150
    int blue_h_min = 90, blue_h_max = 130;
    int blue_s_min = 120, blue_v_min = 150;
    // 红色在 H 上跨 0，必须拆两段
    int red_h1_min = 0,  red_h1_max = 12;
    int red_h2_min = 160, red_h2_max = 179;
    int red_s_min = 120, red_v_min = 150;

    // ---- 灯条候选筛选（面积/长宽比与距离强相关，必须按实际画面调）----
    // 实测 1.9m 处：灯条约 24×12 px、面积 ~260、长宽比 ~2.0
    double bar_min_area   = 80.0;
    double bar_max_area   = 3000.0;   // 场地蓝线实测 10824 → 被这一步直接过滤
    double bar_min_aspect = 1.2;
    double bar_max_aspect = 3.2;      // 场地蓝线有 4.19 / 9.12 的，被过滤
    double bar_min_fill   = 0.55;     // 轮廓面积 / 最小外接矩形面积

    // ---- 4 灯条成"十字"的分组约束 ----
    // 4 个灯条中心构成正方形：边长 = 67.2mm，灯条长 = 41mm → side/bar_len = 1.64
    double square_side_bar_ratio_min = 1.15;
    double square_side_bar_ratio_max = 2.30;
    double square_diag_tol           = 0.25;  // 对角线/边长 与 √2 的相对误差容限
};

// 相机内参（仿真相机：1280×720，水平 FOV 60°，无畸变）
// fx = fy = (W/2)/tan(hfov/2) = 640/tan(30°)
constexpr int    CAM_W = 1280;
constexpr int    CAM_H = 720;
constexpr double CAM_FX = 1108.5130;
constexpr double CAM_FY = 1108.5130;
constexpr double CAM_CX = 640.0;
constexpr double CAM_CY = 360.0;
