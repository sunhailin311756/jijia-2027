# 贡献指南

本仓库是 2027 机甲杯参赛队的工作仓库。目标不是“文件都放进来”，而是**每个考核项都能追溯到交付物、负责人和证据**。

## 1. 分支

| 分支 | 用途 | 示例 |
|---|---|---|
| `main` | 可提交 / 可演示的稳定版本 | — |
| `mech/<模块>-<短描述>` | 机械设计、图纸、BOM、仿真 | `mech/chassis-3roller` |
| `elec/<模块>-<短描述>` | 硬件、固件、线束 | `elec/serial-debug` |
| `vision/<模块>-<短描述>` | 视觉算法、数据、模型 | `vision/energy-target-pnp` |
| `docs/<主题>` | 规则、考核、会议、流程 | `docs/midterm-checklist` |
| `fix/<主题>` | 修复 | `fix/broken-link` |

- 一个 PR 只做一件事；跨组接口变更（机械 ↔ 电控 ↔ 视觉）必须同时 @ 双方负责人。
- 不直接 push `main`；至少 1 名同方向成员 review；单人队伍可自审，但要在 PR 里写清自查证据。队长对提交物、合规和跨组接口有一票否决。
- 合并前必须通过 `python tools/check_repo.py`（CI 也会跑）。

## 2. 提交信息

使用 Conventional Commits：

```
<type>(<scope>): <subject>

<body 可选>
```

常用 type：`feat`、`fix`、`docs`、`refactor`、`test`、`chore`、`ci`。

示例：

```
feat(mech/chassis): add 15.1° ramp climb simulation
docs(midterm): map mechanical items to submission files
fix(elec/firmware): cut motor output within 2 s stall
```

## 3. 目录与命名

- 新文件放到对应考核 / 模块目录，不要新建“杂项”“临时”顶层目录。
- 文件名：`YYYYMMDD_主题_版本.扩展名`，例如 `20261218_中期考核_机械_v1.0.zip`。
- 每个模块目录必须有 `README.md`，写清：对应考核项、官方约束、输入/输出、接口、验证证据、负责人、状态。
- 官方文件只读，不改名、不编辑；新版另存并登记。

## 4. 大文件与 Git LFS

以下类型必须走 LFS（`.gitattributes` 已配置）：

- CAD：`.SLDPRT`、`.SLDASM`、`.SLDDRW`、`.STEP`、`.STP`、`.STL`、`.3MF`
- 视频：`.mp4`、`.mov`、`.avi`、`.mkv`
- 模型权重：`.onnx`、`.pt`、`.pth`、`.engine`、`.rknn`

首次使用：

```powershell
git lfs install
git lfs track "*.SLDPRT"
```

注意事项：

- 单个文件建议 ≤50 MB；超过 100 MB 的文件不要直接提交，放外部网盘 / Release，并在 README 写链接。
- 原始数据集、`*.zip` 提交包、`*.exe` 安装包、构建产物不入库。
- 提交前 `git status` 看一眼，别把 `build/`、`dist/`、`__pycache__/` 带进去。

## 5. 不要提交

- 密钥、token、`.env`、私钥、账号密码。
- 官方 PDF 的修改版；只读引用。
- 原始数据集、模型训练输出、录屏原片（用 LFS 或外链）。
- 无用的压缩包、安装包、IDE 缓存。

## 6. PR 检查清单

- [ ] 改动对应哪个考核项 / 模块？在 PR 描述里写清。
- [ ] 是否触碰官方硬约束（尺寸、重量、电压、急停、发射装置、气源）？附自查结果。
- [ ] 是否更新对应阶段页（[`00_赛事流程/`](00_赛事流程/README.md)）与模块 `README.md`？
- [ ] 是否更新 [`docs/03_中期考核/进度矩阵.md`](docs/03_中期考核/进度矩阵.md)？
- [ ] 新增文件是否放对目录？大文件是否走 LFS？
- [ ] 是否新增/修改跨组接口？双方负责人是否确认？
- [ ] 是否包含可复现证据（截图、视频、报告、测试记录）？
- [ ] `python tools/check_repo.py` 是否通过？

## 7. 评审与合并

| 改动类型 | 必须 review |
|---|---|
| 机械设计 / 图纸 / BOM | 机械负责人 |
| 硬件原理图 / PCB / 线束 | 电硬负责人 |
| 固件 / 通信 / 控制 | 电软负责人 |
| 视觉模型 / 标定 / 部署 | 视觉负责人 |
| 规则、考核、提交物、合规 | 队长 |
| 跨组接口 | 双方负责人 + 队长 |

## 8. 每周节奏

- **周日 22:00 前**：更新进度矩阵、周报、任务状态。
- **周一 20:00**：周会只看“逾期 / 7 天内到期 / 卡点”，每个卡点落到“谁、哪天、做什么”。
- **每次评审后 24h 内**：会议纪要进 [`05_赛事管理/会议/`](05_赛事管理/会议/README.md)，决策进 [`05_赛事管理/决策/`](05_赛事管理/决策/0001-得分路线.md)。
- **每个 Gate 前**：按 [`docs/03_中期考核/README.md`](docs/03_中期考核/README.md) 的清单自查，证据归档后再提交。
