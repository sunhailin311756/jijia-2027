#!/usr/bin/env python3
"""把 aimbot 存的帧序列合成为 mp4。

用法：
    python3 tools/make_video.py out/demo_frames out/task4_demo.mp4 [fps=5]
"""
import glob
import os
import sys

import cv2


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "out/demo_frames"
    dst = sys.argv[2] if len(sys.argv) > 2 else "out/demo.mp4"
    fps = float(sys.argv[3]) if len(sys.argv) > 3 else 5.0

    files = sorted(glob.glob(os.path.join(src, "frame_*.jpg")))
    if not files:
        print("没找到帧:", src)
        return 1
    first = cv2.imread(files[0])
    h, w = first.shape[:2]
    out = cv2.VideoWriter(dst, cv2.VideoWriter_fourcc(*"mp4v"), fps, (w, h))
    n = 0
    for f in files:
        im = cv2.imread(f)
        if im is not None and im.shape[:2] == (h, w):
            out.write(im)
            n += 1
    out.release()
    print(f"合成 {n} 帧 -> {dst} ({w}x{h} @ {fps:.1f}fps, {n/fps:.1f}s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
