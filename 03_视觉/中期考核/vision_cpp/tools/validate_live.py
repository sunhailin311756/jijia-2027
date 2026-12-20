#!/usr/bin/env python3
"""在线验证：抓一帧 + 云台姿态 + 裁判真值 → 跑 C++ detect_pose → 与真值对比。

用法：
    source /opt/ros/jazzy/setup.bash
    source ~/mecha2027_build/ros2_install/setup.bash
    python3 tools/validate_live.py
"""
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

from robomini_interfaces.msg import GimbalToVision, RuneState

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BIN = os.path.join(ROOT, "build", "detect_pose")
AXIS = (0.0, -0.116, 0.928)
R = 0.350
TEAM = "blue"


class Grab(Node):
    def __init__(self):
        super().__init__("validate_live")
        self.frame = None
        self.gimbal = None
        self.rune = None
        qos = QoSProfile(depth=1, history=HistoryPolicy.KEEP_LAST,
                         reliability=ReliabilityPolicy.BEST_EFFORT)
        self.create_subscription(Image, "/camera/image_raw", self.on_img, qos)
        self.create_subscription(GimbalToVision, "/gimbal_to_vision", self.on_gim, 10)
        self.create_subscription(RuneState, "/rune/state", self.on_rune, 10)

    def on_img(self, m):
        buf = np.frombuffer(m.data, np.uint8).reshape(m.height, m.step)[:, : m.width * 3]
        self.frame = cv2.cvtColor(buf.reshape(m.height, m.width, 3), cv2.COLOR_RGB2BGR)

    def on_gim(self, m):
        self.gimbal = m

    def on_rune(self, m):
        self.rune = m


def main():
    rclpy.init()
    n = Grab()
    t0 = time.time()
    while time.time() - t0 < 30 and (n.frame is None or n.gimbal is None or n.rune is None):
        rclpy.spin_once(n, timeout_sec=0.05)
    if n.frame is None or n.gimbal is None or n.rune is None:
        print("等待超时：frame=%s gimbal=%s rune=%s" % (
            n.frame is not None, n.gimbal is not None, n.rune is not None))
        n.destroy_node(); rclpy.shutdown()
        return 1

    rdir = os.path.join(ROOT, "out")
    os.makedirs(rdir, exist_ok=True)
    img_path = os.path.join(rdir, "live_validate.png")
    cv2.imwrite(img_path, n.frame)

    yaw_deg = math.degrees(n.gimbal.yaw)
    pitch_deg = math.degrees(n.gimbal.pitch)
    print(f"云台实测: yaw={yaw_deg:+.2f}° pitch={pitch_deg:+.2f}°  阶段={n.rune.mode} score={n.rune.score}")

    cmd = [BIN, img_path, "--yaw", f"{yaw_deg}", "--pitch", f"{pitch_deg}",
           "--team", TEAM, "--json"]
    out = subprocess.run(cmd, capture_output=True, text=True)
    if out.returncode != 0:
        print("detect_pose 失败:", out.stderr)
        n.destroy_node(); rclpy.shutdown()
        return 1
    res = json.loads(out.stdout.strip().splitlines()[-1])

    # 真值：待激活靶世界坐标
    states = list(n.rune.target_states)
    angles = list(n.rune.target_angles)
    pending = states.index(1) if 1 in states else -1
    if pending < 0:
        print("当前没有待激活靶（states=%s）" % states)
        n.destroy_node(); rclpy.shutdown()
        return 0
    th = angles[pending]
    truth = (AXIS[0] + R * math.cos(th), AXIS[1], AXIS[2] + R * math.sin(th))
    print(f"真值: pending={pending} 角度={math.degrees(th):+.2f}° 世界=({truth[0]:+.4f},{truth[1]:+.4f},{truth[2]:+.4f})")

    if not res.get("ok"):
        print("C++ 未解出位姿:", res)
        n.destroy_node(); rclpy.shutdown()
        return 1

    est = res["target_world"]
    err = [est[i] - truth[i] for i in range(3)]
    dist_err = math.sqrt(sum(e * e for e in err))
    print(f"C++ 估计: 世界=({est[0]:+.4f},{est[1]:+.4f},{est[2]:+.4f})  距离={res['distance']:.4f}m "
          f"重投影={res['reproj']:.3f}px")
    print(f"误差: dx={err[0]*1000:+.1f}mm dy={err[1]*1000:+.1f}mm dz={err[2]*1000:+.1f}mm  "
          f"总={dist_err*1000:.1f}mm")
    print(f"云台角: yaw={math.degrees(res['yaw']):+.3f}° pitch={math.degrees(res['pitch']):+.3f}°  "
          f"dYaw={math.degrees(res['d_yaw']):+.3f}° dPitch={math.degrees(res['d_pitch']):+.3f}°")
    print(f"标注图: {os.path.join(rdir, 'validate_annotated.png')}")
    subprocess.run([BIN, img_path, "--yaw", f"{yaw_deg}", "--pitch", f"{pitch_deg}",
                    "--team", TEAM, "--out", os.path.join(rdir, "validate_annotated.png")],
                   capture_output=True)

    n.destroy_node(); rclpy.shutdown()
    return 0


if __name__ == "__main__":
    sys.exit(main())
