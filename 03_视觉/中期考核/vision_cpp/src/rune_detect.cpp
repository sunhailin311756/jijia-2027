#include "rune_detect.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <opencv2/imgproc.hpp>

namespace {

// 灯条长轴方向（由 RotatedRect 得到）
double long_axis_angle(const cv::RotatedRect& r, double& long_side) {
    double w = r.size.width, h = r.size.height;
    long_side = std::max(w, h);
    // OpenCV RotatedRect: width 方向与 angle 对应
    double a = r.angle;  // 度
    if (w >= h) {
        // 长轴 = width 方向
        return a;
    }
    return a + 90.0;
}

}  // namespace

std::vector<LightBar> detect_bars(const cv::Mat& bgr, const DetectionConfig& cfg) {
    cv::Mat hsv;
    cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);

    cv::Mat mask = cv::Mat::zeros(hsv.size(), CV_8UC1);
    if (cfg.team == "blue") {
        cv::inRange(hsv, cv::Scalar(cfg.blue_h_min, cfg.blue_s_min, cfg.blue_v_min),
                    cv::Scalar(cfg.blue_h_max, 255, 255), mask);
    } else {
        cv::Mat m1, m2;
        cv::inRange(hsv, cv::Scalar(cfg.red_h1_min, cfg.red_s_min, cfg.red_v_min),
                    cv::Scalar(cfg.red_h1_max, 255, 255), m1);
        cv::inRange(hsv, cv::Scalar(cfg.red_h2_min, cfg.red_s_min, cfg.red_v_min),
                    cv::Scalar(cfg.red_h2_max, 255, 255), m2);
        mask = m1 | m2;
    }

    // 小闭运算，补灯条内部可能的空洞/断口
    cv::Mat k = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3));
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, k);

    std::vector<std::vector<cv::Point>> cnts;
    cv::findContours(mask, cnts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    std::vector<LightBar> out;
    for (const auto& c : cnts) {
        double area = cv::contourArea(c);
        if (area < cfg.bar_min_area || area > cfg.bar_max_area) continue;

        cv::RotatedRect rect = cv::minAreaRect(c);
        double w = rect.size.width, h = rect.size.height;
        if (w <= 0 || h <= 0) continue;
        double long_side = std::max(w, h), short_side = std::min(w, h);
        double aspect = long_side / short_side;
        if (aspect < cfg.bar_min_aspect || aspect > cfg.bar_max_aspect) continue;

        double fill = area / (w * h);
        if (fill < cfg.bar_min_fill) continue;

        LightBar b;
        b.center = rect.center;
        b.rect = rect;
        b.area = area;
        b.aspect = aspect;
        b.len_px = long_side;
        b.angle_deg = long_axis_angle(rect, long_side);
        out.push_back(b);
    }
    return out;
}

std::vector<PendingTarget> find_pending_targets(const std::vector<LightBar>& bars,
                                                const DetectionConfig& cfg) {
    std::vector<PendingTarget> res;
    const int n = static_cast<int>(bars.size());
    if (n < 4) return res;

    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            for (int k = j + 1; k < n; ++k) {
                for (int l = k + 1; l < n; ++l) {
                    const int idx[4] = {i, j, k, l};
                    cv::Point2f p[4];
                    double mean_bar_len = 0.0;
                    for (int m = 0; m < 4; ++m) {
                        p[m] = bars[idx[m]].center;
                        mean_bar_len += bars[idx[m]].len_px;
                    }
                    mean_bar_len *= 0.25;
                    if (mean_bar_len < 1e-6) continue;

                    // 6 个两两距离
                    double d[6];
                    int q = 0;
                    for (int a = 0; a < 4; ++a) {
                        for (int b = a + 1; b < 4; ++b) {
                            d[q++] = cv::norm(p[a] - p[b]);
                        }
                    }
                    std::sort(d, d + 6);
                    double side_mean = 0.25 * (d[0] + d[1] + d[2] + d[3]);
                    if (side_mean < 1e-6) continue;

                    // 4 条边长度接近
                    double max_dev = 0.0;
                    for (int m = 0; m < 4; ++m) {
                        max_dev = std::max(max_dev, std::fabs(d[m] - side_mean) / side_mean);
                    }
                    if (max_dev > 0.20) continue;

                    // 对角线/边长 ≈ √2
                    double diag_mean = 0.5 * (d[4] + d[5]);
                    double diag_ratio = diag_mean / side_mean;
                    if (std::fabs(diag_ratio - 1.41421356) > cfg.square_diag_tol) continue;

                    // 正方形边长与灯条长度成比例（scale-invariant）
                    double ratio = side_mean / mean_bar_len;
                    if (ratio < cfg.square_side_bar_ratio_min ||
                        ratio > cfg.square_side_bar_ratio_max) continue;

                    PendingTarget t;
                    cv::Point2f c(0, 0);
                    for (int m = 0; m < 4; ++m) {
                        t.bars[m] = bars[idx[m]];
                        c += p[m];
                    }
                    t.center = c * 0.25f;
                    t.square_fit = max_dev + std::fabs(diag_ratio - 1.41421356);
                    res.push_back(t);
                }
            }
        }
    }
    std::sort(res.begin(), res.end(),
              [](const PendingTarget& a, const PendingTarget& b) {
                  return a.square_fit < b.square_fit;
              });
    return res;
}
// ===== 题1三态扩展：查找已激活靶（径向两侧2根亮灯条） =====
std::vector<ActiveTarget> find_active_targets(
    const std::vector<LightBar>& bars,
    const std::vector<PendingTarget>& pendings,
    const DetectionConfig& cfg) {

    std::vector<ActiveTarget> res;
    const int n = static_cast<int>(bars.size());
    if (n < 2) return res;

    std::vector<bool> blocked(n, false);
    for (const auto& t : pendings) {
        for (int i = 0; i < n; ++i) {
            for (int m = 0; m < 4; ++m) {
                if (cv::norm(bars[i].center - t.bars[m].center) < 2.0) {
                    blocked[i] = true;
                    break;
                }
            }
        }
    }

    struct PairCand { int i, j; double fit; cv::Point2f center; };
    std::vector<PairCand> cands;
    const double PI = 3.14159265358979323846;

    for (int i = 0; i < n; ++i) {
        if (blocked[i]) continue;
        for (int j = i + 1; j < n; ++j) {
            if (blocked[j]) continue;

            cv::Point2f diff = bars[j].center - bars[i].center;
            double d = cv::norm(diff);
            if (d < 1e-6) continue;

            double mean_len = 0.5 * (bars[i].len_px + bars[j].len_px);
            if (mean_len < 1e-6) continue;

            double ratio = d / mean_len;
            if (ratio < 1.75 || ratio > 3.30) continue;

            double len_diff = std::fabs(bars[i].len_px - bars[j].len_px) / mean_len;
            if (len_diff > 0.35) continue;

            cv::Point2f u = diff / d;
            double ai = bars[i].angle_deg * PI / 180.0;
            double aj = bars[j].angle_deg * PI / 180.0;
            cv::Point2f vi(static_cast<float>(std::cos(ai)),
                           static_cast<float>(std::sin(ai)));
            cv::Point2f vj(static_cast<float>(std::cos(aj)),
                           static_cast<float>(std::sin(aj)));

            double par_i = std::fabs(vi.dot(u));
            double par_j = std::fabs(vj.dot(u));
            double par_ij = std::fabs(vi.dot(vj));
            if (par_i < 0.70 || par_j < 0.70 || par_ij < 0.70) continue;

            cv::Point2f c = (bars[i].center + bars[j].center) * 0.5f;
            double fit = len_diff + std::fabs(ratio - 2.317) +
                         (1.0 - par_i) + (1.0 - par_j);
            cands.push_back({i, j, fit, c});
        }
    }

    std::sort(cands.begin(), cands.end(),
        [](const PairCand& a, const PairCand& b) { return a.fit < b.fit; });

    std::vector<bool> used(n, false);
    for (const auto& c : cands) {
        if (used[c.i] || used[c.j]) continue;
        used[c.i] = used[c.j] = true;

        ActiveTarget t;
        t.bars[0] = bars[c.i];
        t.bars[1] = bars[c.j];
        t.center = c.center;
        t.fit = c.fit;
        res.push_back(t);
    }
    return res;
}

void draw_active(cv::Mat& img, const ActiveTarget& t, const std::string& label) {
    for (const auto& b : t.bars) {
        cv::Point2f v[4];
        b.rect.points(v);
        for (int i = 0; i < 4; ++i) {
            cv::line(img, v[i], v[(i + 1) % 4],
                     cv::Scalar(0, 255, 0), 2, cv::LINE_AA);
        }
    }
    cv::circle(img, t.center, 5, cv::Scalar(0, 255, 0), -1);
    cv::putText(img, label,
                cv::Point(static_cast<int>(t.center.x) - 60,
                          static_cast<int>(t.center.y) - 55),
                cv::FONT_HERSHEY_SIMPLEX, 0.7,
                cv::Scalar(0, 255, 0), 2, cv::LINE_AA);
}

void draw_unactivated_hint(cv::Mat& img) {
    cv::putText(img, "UNACTIVATED", cv::Point(20, 110),
                cv::FONT_HERSHEY_SIMPLEX, 0.9,
                cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
}
void draw_bars(cv::Mat& img, const std::vector<LightBar>& bars) {
    for (const auto& b : bars) {
        cv::Point2f v[4];
        b.rect.points(v);
        for (int i = 0; i < 4; ++i) {
            cv::line(img, v[i], v[(i + 1) % 4], cv::Scalar(0, 255, 0), 1, cv::LINE_AA);
        }
        cv::circle(img, b.center, 2, cv::Scalar(0, 255, 0), -1);
    }
}

void draw_pending(cv::Mat& img, const PendingTarget& t, const std::string& label) {
    // 粗框：包住 4 个灯条
    std::vector<cv::Point2f> pts;
    for (const auto& b : t.bars) pts.push_back(b.center);
    cv::RotatedRect rr = cv::minAreaRect(pts);
    cv::Point2f v[4];
    rr.points(v);
    for (int i = 0; i < 4; ++i) {
        cv::line(img, v[i], v[(i + 1) % 4], cv::Scalar(0, 0, 255), 2, cv::LINE_AA);
    }
    cv::circle(img, t.center, 5, cv::Scalar(0, 255, 255), -1);
    cv::Point2f vc[4] = {cv::Point2f(-1, 0), cv::Point2f(1, 0),
                         cv::Point2f(0, -1), cv::Point2f(0, 1)};
    for (auto& d : vc) {
        cv::line(img, t.center, t.center + d * 14, cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
    }
    cv::putText(img, label, cv::Point(static_cast<int>(t.center.x) - 60,
                                      static_cast<int>(t.center.y) - 55),
                cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 0, 255), 2, cv::LINE_AA);
}
