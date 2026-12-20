# 视觉 / 算法 · 中期考核材料

> 来源：队友 2026-12-20 提供的 `任务1-4（算法）.zip` + `vision_cpp_merged.zip`。
> 原始 zip 已移到仓库外 `F:\学校\活动\机甲杯\视觉_原始压缩包_20261220`（`.gitignore` 忽略 `*.zip`，不进 Git）。
> 已整理进仓库；排除了重复的嵌套 zip、`desktop.ini`、`vision_cpp/.git`、`vision_cpp/log/` 和 `.bak` 备份。

## 1. 材料清单

| 任务 | 内容 | 路径 |
|---|---|---|
| 任务一 · 灯效识别 | 技术文档、三态识别代码（docx）、4 个结果图、1 个视频 | [`任务一/`](任务一/) |
| 任务 2 · 相机调用 | 技术文档、摄像头调用代码（docx）、相机画面截图 | [`任务2/`](任务2/) |
| 任务 3 · 位姿解算 | 技术文档、`record_task3_demo.py`、2 张结果图 | [`任务3/`](任务3/) |
| 任务 4 · 仿真打靶 | 技术文档、`aimbot_node.cpp`、mp4 + webm 录屏、结果图 | [`任务4/`](任务4/) |
| 代码工程 | C++17 / ROS 2 Jazzy / OpenCV 4.6，题 3 + 题 4 | [`vision_cpp/`](vision_cpp/README.md) |
| 仿真环境 | `tianze-dev/robomini_sim`，commit `7cb6561` | [`仿真环境.md`](仿真环境.md) |

## 2. 代码工程

- 包名：`mecha2027_vision`（ament_cmake）
- 语言：C++17 / ROS 2 Jazzy / OpenCV 4.6
- 主要文件：
  - `include/config.hpp`：相机内参 + HSV / 灯条 / 分组阈值
  - `include/geometry.hpp`：场地几何、坐标变换、弹道解算
  - `include/rune_detect.hpp` / `src/rune_detect.cpp`：灯条检测 + 4 灯条十字分组
  - `include/pose_solve.hpp` / `src/pose_solve.cpp`：PnP 位姿 + 瞄准转角
  - `src/offline_main.cpp`：题 3 离线位姿解算
  - `src/aimbot_node.cpp`：题 4 自瞄节点
  - `tools/validate_live.py`、`tools/make_video.py`、`tools/record_task3_demo.py`
- 构建 / 运行说明：[`vision_cpp/README.md`](vision_cpp/README.md)
- 题 3 + 题 4 技术文档：[`vision_cpp/docs/技术文档_题3题4.md`](vision_cpp/docs/技术文档_题3题4.md)

## 3. 提交前还要补

- `README_提交说明.md`（队名、队伍编号、方向、负责人、仓库地址、仿真环境版本、文件清单、已知问题）
- 提交包 zip（从本目录整理，不要把原始大 zip 重复塞进 Git）
- 官网提交回执
- 确认任务 1 / 2 的代码是否是 docx 中的片段；如果是，最好抽出可运行源码
- 仿真环境已记录：[`仿真环境.md`](仿真环境.md)（`robomini_sim` @ `7cb6561`）；仍需补本队实际运行日志 / 命中结果
- 确认 `vision_cpp` 能在干净环境按 README 构建（ROS 2 Jazzy + OpenCV 4.6）

## 4. 对应官方考核

| 题 | 内容 | 分值 | 本目录对应 |
|---|---|---:|---|
| 1 | 识别“待激活 / 已激活”灯效并标注 | 10 | `任务一/` |
| 2 | 调用相机并实时显示 | 10 | `任务2/` |
| 3 | 解算待激活靶位姿 + 枪管转角 | 10 | `任务3/` + `vision_cpp/` |
| 4 | 官方仿真环境部署 + 各阶段击打 | 40 | `任务4/` + `vision_cpp/` |

官方依据：[`../../docs/03_中期考核/视觉.md`](../../docs/03_中期考核/视觉.md)。
