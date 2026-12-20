# mecha2027_vision · 机甲杯算法组（题 3 + 题 4）

C++ / ROS 2 Jazzy / OpenCV 4.6。中期考核算法方向题 3（位姿解算）与题 4（仿真打靶）的实现。

## 目录

```
vision_cpp/
├── CMakeLists.txt / package.xml   # ament_cmake 包 mecha2027_vision
├── include/
│   ├── config.hpp       # 相机内参 + HSV / 灯条 / 分组阈值（调参只改这里）
│   ├── geometry.hpp     # 场地几何、坐标变换、弹道解算
│   ├── rune_detect.hpp  # 灯条检测 + 4 灯条十字分组
│   └── pose_solve.hpp   # PnP 位姿 + 瞄准转角
├── src/
│   ├── rune_detect.cpp
│   ├── pose_solve.cpp
│   ├── offline_main.cpp   # 离线工具 detect_pose：读图 → 位姿 + 转角 + 标注图
│   └── aimbot_node.cpp    # 题 4 自瞄节点（相机 → 检测 → PnP → 云台/开火）
├── tools/
│   ├── validate_live.py    # 在线验证：与裁判真值对比
│   └── make_video.py       # 帧序列 → mp4
├── docs/
│   └── 技术文档_题3题4.md
└── out/                    # 输出图 / 视频 / 帧序列
```

## 构建

> 本工作区路径含空格，build/install 必须放到无空格路径。

### 1. 先构建仿真环境

仿真环境：[`tianze-dev/robomini_sim`](https://github.com/tianze-dev/robomini_sim)（记录版本 `7cb6561`，说明见 [`../仿真环境.md`](../仿真环境.md)）。

```bash
git clone https://github.com/tianze-dev/robomini_sim.git
cd robomini_sim
scripts/build.sh
```

### 2. 再构建本包

```bash
source /opt/ros/jazzy/setup.bash
source <robomini_sim>/ros2_ws/install/setup.bash
cd 03_视觉/中期考核/vision_cpp
colcon build --base-paths . \
  --build-base ~/mecha2027_build/vision_build \
  --install-base ~/mecha2027_build/vision_install \
  --symlink-install
```

## 运行

```bash
source /opt/ros/jazzy/setup.bash
source <robomini_sim>/ros2_ws/install/setup.bash
source ~/mecha2027_build/vision_install/setup.bash

# 题 3：离线位姿解算（out/frames/live_00.png 需自备）
~/mecha2027_build/vision_install/mecha2027_vision/lib/mecha2027_vision/detect_pose \
    out/frames/live_00.png --out out/annotated.png

# 题 4：仿真自瞄（先起仿真）
ros2 launch robomini_sim sim.launch.py gui:=true
ros2 run mecha2027_vision aimbot_node --ros-args -p verbose:=true
```

常用参数：

| 参数 | 默认 | 说明 |
|---|---|---|
| `team` | `blue` | 阵营 |
| `fire` | `true` | 是否允许开火 |
| `tol_yaw` / `tol_pitch` | `0.020` rad | 对准容差 |
| `settle_frames` | `2` | 连续对准帧数后才开火 |
| `lead` | `true` | 旋转靶提前量 |
| `lead_extra` | `0` | 额外提前时间（补偿处理延迟） |
| `search_pitch_deg` | `15` | 丢目标时的搜索俯仰 |
| `video_every` | `5` | 每 N 帧存一帧（`frame_dir`）或写一帧（`video_out`） |
| `frame_dir` | 空 | 存帧目录（推荐，跑完再合成视频） |
| `verbose` | `false` | 每秒打印跟踪信息 |
