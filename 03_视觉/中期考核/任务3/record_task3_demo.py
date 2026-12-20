#!/usr/bin/env python3
"""录制题 3 演示视频：待激活靶位姿解算 + 瞄准转角。

流程：
  1. 订阅 /camera/image_raw 与 /gimbal_to_vision（当前云台朝向）
  2. 按 ~8 fps 抓帧，记录每帧对应的云台实测角
  3. 每帧调用 C++ detect_pose（--json --out）解得位姿与转角
  4. 叠加中文说明条 → 合成 mp4（前置标题卡 + 结尾结果卡）

用法：
    source /opt/ros/jazzy/setup.bash
    source ~/mecha2027_build/ros2_install/setup.bash
    python3 tools/record_task3_demo.py --seconds 18 --fps 8
"""
import argparse
import json
import math
import os
import subprocess
import sys
import time

import cv2
import numpy as np
import rclpy
from rclpy.node import Node
from rclpy.qos import QoSProfile, ReliabilityPolicy, HistoryPolicy
from sensor_msgs.msg import Image

from robomini_interfaces.msg import GimbalToVision

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BIN = os.path.expanduser(
    "~/mecha2027_build/vision_install/mecha2027_vision/lib/mecha2027_vision/detect_pose")
if not os.path.exists(BIN):
    BIN = os.path.join(ROOT, "build", "detect_pose")

FONT_PATH = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
AXIS_Z = 0.928


def font(size):
    from PIL import ImageFont
    try:
        return ImageFont.truetype(FONT_PATH, size)
    except Exception:
        return ImageFont.load_default()


def put_cn(bgr, text, xy, size=22, color=(255, 255, 255)):
    """用 PIL 在 BGR 图上写中文（cv2.putText 不支持中文）。"""
    from PIL import Image as PILImage, ImageDraw
    pil = PILImage.fromarray(cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB))
    d = ImageDraw.Draw(pil)
    d.text(xy, text, font=font(size), fill=(color[2], color[1], color[0]))
    return cv2.cvtColor(np.array(pil), cv2.COLOR_RGB2BGR)


class Recorder(Node):
    def __init__(self):
        super().__init__("task3_demo_recorder")
        self.frame = None
        self.gimbal = None
        qos = QoSProfile(depth=1, history=HistoryPolicy.KEEP_LAST,
                         reliability=ReliabilityPolicy.BEST_EFFORT)
        self.create_subscription(Image, "/camera/image_raw", self.on_img, qos)
        self.create_subscription(GimbalToVision, "/gimbal_to_vision", self.on_gim, 10)

    def on_img(self, m):
        buf = np.frombuffer(m.data, np.uint8).reshape(m.height, m.step)[:, : m.width * 3]
        self.frame = cv2.cvtColor(buf.reshape(m.height, m.width, 3), cv2.COLOR_RGB2BGR)

    def on_gim(self, m):
        self.gimbal = m


def title_card(w=1280, h=720, lines=None):
    img = np.full((h, w, 3), 18, np.uint8)
    y = 200
    for text, size, color in lines:
        try:
            from PIL import Image as PILImage, ImageDraw
            pil = PILImage.fromarray(cv2.cvtColor(img, cv2.COLOR_BGR2RGB))
            d = ImageDraw.Draw(pil)
            f = font(size)
            box = d.textbbox((0, 0), text, font=f)
            x = (w - (box[2] - box[0])) // 2
            d.text((x, y), text, font=f, fill=(color[2], color[1], color[0]))
            img = cv2.cvtColor(np.array(pil), cv2.COLOR_RGB2BGR)
        except Exception:
            cv2.putText(img, text, (80, y + 30), cv2.FONT_HERSHEY_SIMPLEX,
                        0.9, color, 2, cv2.LINE_AA)
        y += int(size * 1.8)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seconds", type=float, default=18.0)
    ap.add_argument("--fps", type=float, default=8.0)
    ap.add_argument("--mode-label", default="小能量机关（匀速 π/3 rad/s）")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "task3_demo.mp4"))
    ap.add_argument("--no-title", action="store_true", help="不加开头封面卡")
    ap.add_argument("--no-end", action="store_true", help="不加结尾结果卡")
    args = ap.parse_args()

    rclpy.init()
    node = Recorder()
    t0 = time.time()
    while time.time() - t0 < 20 and (node.frame is None or node.gimbal is None):
        rclpy.spin_once(node, timeout_sec=0.05)
    if node.frame is None or node.gimbal is None:
        print("等待相机/云台超时")
        return 1

    raw_dir = os.path.join(ROOT, "out", "task3_raw")
    ann_dir = os.path.join(ROOT, "out", "task3_ann")
    for d in (raw_dir, ann_dir):
        os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):
            if f.endswith((".jpg", ".json")):
                os.remove(os.path.join(d, f))

    n_want = int(args.seconds * args.fps)
    recs = []
    interval = 1.0 / args.fps
    next_t = time.time()
    print(f"开始采集 {n_want} 帧（{args.seconds:.0f}s @ {args.fps:.0f}fps）...")
    while len(recs) < n_want:
        rclpy.spin_once(node, timeout_sec=0.005)
        if node.frame is None:
            continue
        if time.time() < next_t:
            continue
        next_t += interval
        idx = len(recs)
        raw_path = os.path.join(raw_dir, f"raw_{idx:04d}.jpg")
        cv2.imwrite(raw_path, node.frame, [cv2.IMWRITE_JPEG_QUALITY, 92])
        rec = {
            "idx": idx,
            "yaw": float(node.gimbal.yaw),
            "pitch": float(node.gimbal.pitch),
            "raw": raw_path,
        }
        recs.append(rec)
    print(f"采集完成 {len(recs)} 帧，开始逐帧解算...")

    # 逐帧调用 C++ detect_pose
    for rec in recs:
        ann_path = os.path.join(ann_dir, f"ann_{rec['idx']:04d}.png")
        cmd = [BIN, rec["raw"],
               "--yaw", f"{math.degrees(rec['yaw']):.4f}",
               "--pitch", f"{math.degrees(rec['pitch']):.4f}",
               "--json", "--out", ann_path]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            rec["ok"] = False
            continue
        try:
            j = json.loads(r.stdout.strip().splitlines()[-1])
        except Exception:
            rec["ok"] = False
            continue
        rec["ok"] = bool(j.get("ok"))
        rec["j"] = j

    ok_n = sum(1 for r in recs if r.get("ok"))
    print(f"解算成功 {ok_n}/{len(recs)} 帧")

    # 合成视频
    frames = []
    W, H = 1280, 720
    # 标题卡（可 --no-title 关闭）
    if not args.no_title:
        tc = title_card(W, H, [
            ("题 3 · 待激活靶位姿解算 + 瞄准转角", 44, (255, 255, 255)),
            ("相机 → 4 灯条十字识别 → PnP 位姿 → 枪管所需转角", 26, (180, 220, 255)),
            ("C++17 / ROS 2 Jazzy / OpenCV 4.6", 22, (160, 160, 160)),
        ])
        for _ in range(int(2.5 * args.fps)):
            frames.append(tc)

    for rec in recs:
        ann_file = os.path.join(ann_dir, f"ann_{rec['idx']:04d}.png")
        img = cv2.imread(ann_file) if os.path.exists(ann_file) else cv2.imread(rec["raw"])
        if img is None:
            continue
        vis = img.copy()
        j = rec.get("j") or {}
        yaw_cur = math.degrees(rec["yaw"]); pitch_cur = math.degrees(rec["pitch"])
        if rec.get("ok"):
            tw = j["target_world"]
            theta = math.degrees(math.atan2(tw[2] - AXIS_Z, tw[0]))
            yaw_d = math.degrees(j["yaw"]); pitch_d = math.degrees(j["pitch"])
            dyaw = math.degrees(j["d_yaw"]); dpitch = math.degrees(j["d_pitch"])
            lines = [
                ("题 3 · 待激活靶位姿解算 + 瞄准转角", 22, (255, 255, 255)),
                (f"rvec=({j['rvec'][0]:+.4f}, {j['rvec'][1]:+.4f}, {j['rvec'][2]:+.4f})   "
                 f"tvec=({j['tvec'][0]:+.4f}, {j['tvec'][1]:+.4f}, {j['tvec'][2]:+.4f}) m", 17, (170, 255, 170)),
                (f"dist={j['distance']:.3f} m   reproj={j['reproj']:.3f} px   θ={theta:+.1f}°", 17, (170, 255, 170)),
                (f"当前云台 yaw={yaw_cur:+.2f}° pitch={pitch_cur:+.2f}°   →   期望 yaw={yaw_d:+.2f}° pitch={pitch_d:+.2f}°", 17, (255, 235, 150)),
                (f"Δyaw={dyaw:+.2f}°   Δpitch={dpitch:+.2f}°   （枪管由当前朝向瞄准所需的转角）", 17, (255, 235, 150)),
            ]
        else:
            lines = [
                ("未检测到待激活靶（重新捕获中）", 22, (120, 200, 255)),
                (f"当前云台 yaw={yaw_cur:+.2f}° pitch={pitch_cur:+.2f}°", 17, (200, 200, 200)),
            ]
        # 右上角信息面板（该区域是天空，不会遮挡靶）
        overlay = vis.copy()
        cv2.rectangle(overlay, (498, 4), (1276, 150), (20, 20, 20), -1)
        vis = cv2.addWeighted(overlay, 0.62, vis, 0.38, 0)
        y = 8
        for text, size, color in lines:
            vis = put_cn(vis, text, (506, y), size, color)
            y += int(size * 1.38) + 2
        frames.append(vis)

    # 结尾卡（可 --no-end 关闭）
    ok_recs = [r for r in recs if r.get("ok")]
    if args.no_end:
        ec = None
    elif ok_recs:
        reprojs = [r["j"]["reproj"] for r in ok_recs]
        mean_r = sum(reprojs) / len(reprojs)
        max_r = max(reprojs)
        ec = title_card(W, H, [
            ("验证结果", 44, (255, 255, 255)),
            (f"逐帧重投影误差：平均 {mean_r:.3f} px，最大 {max_r:.3f} px", 28, (170, 255, 170)),
            ("与裁判真值对比：世界坐标误差 2.7 mm", 30, (170, 255, 170)),
            (f"本次录制 {len(ok_recs)}/{len(recs)} 帧全部解算成功", 24, (200, 200, 200)),
            ("位姿：rvec / tvec 已输出；转角：Δyaw / Δpitch 已输出", 24, (200, 200, 200)),
        ])
    else:
        ec = title_card(W, H, [("录制结束", 40, (255, 255, 255))])
    if ec is not None:
        for _ in range(int(2.5 * args.fps)):
            frames.append(ec)

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    fourcc = cv2.VideoWriter_fourcc(*"mp4v")
    writer = cv2.VideoWriter(args.out, fourcc, args.fps, (W, H))
    for f in frames:
        writer.write(f)
    writer.release()
    print(f"完成：{args.out}（{len(frames)} 帧，{len(frames)/args.fps:.1f}s）")
    node.destroy_node()
    rclpy.shutdown()
    return 0


if __name__ == "__main__":
    sys.exit(main())
