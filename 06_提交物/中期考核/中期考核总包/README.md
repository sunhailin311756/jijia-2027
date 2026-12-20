# 中期考核总包（2026-12-20）

> 三个最终提交 zip 已上传到 GitHub Release，可直接下载。
> 原始 zip 保存在仓库外：`F:\学校\活动\机甲杯\中期考核总包_20261220\`。
> 仓库按 `.gitignore` / `check_repo.py` 规则不直接提交 `*.zip`，所以用 Release 提供下载；Git 中保留本索引和已解压的源文件。

## 1. 最终总包

| 方向 | Release 下载 | 大小 | SHA256 |
|---|---|---:|---|
| 机械 | [`mechanical_midterm_20261220.zip`](https://github.com/sunhailin311756/jijia-2027/releases/download/midterm-20261220/mechanical_midterm_20261220.zip) | 11,795,790 | `a23a7381fc812a075fb214a22d66d24122b8b29d98477b0130f0901c53b7594f` |
| 电控 | [`electrical_midterm_20261220.zip`](https://github.com/sunhailin311756/jijia-2027/releases/download/midterm-20261220/electrical_midterm_20261220.zip) | 13,614,071 | `57366c2ad565c525820f4b3c78f8f9dbf5d7b3db2bf02ae2a9beab4eea22359b` |
| 视觉 | [`vision_midterm_20261220.zip`](https://github.com/sunhailin311756/jijia-2027/releases/download/midterm-20261220/vision_midterm_20261220.zip) | 20,427,662 | `63fdea0a9fc61e2a32d239ea775342db66954cad96b51be26795518f538356a1` |

- Release 页面：https://github.com/sunhailin311756/jijia-2027/releases/tag/midterm-20261220
- 机械总包内的 24 版模型单独下载：[`pickup_midterm_24_final.zip`](https://github.com/sunhailin311756/jijia-2027/releases/download/midterm-20261220/pickup_midterm_24_final.zip)（11,544,783 bytes，SHA256 `b45ec832d3c8aaf7d9d7da5455c35c1ebbf5613b6dd0de1a79bfe1beee3e61f2`）

## 2. 包内内容核对

| 方向 | 包内内容 |
|---|---|
| 机械 | `机械_中期考核/拾取车_中期考核_24版.zip`（最终 24 版模型）+ `拾取车机械结构说明.pdf` + `拾取车_中期考核_BOM_v1.1.xlsx`；固定发射架未提交 |
| 电控 | `01_硬件/`、`02_固件/` README；`中期考核/` STM32 工程 + `项目说明.txt` + `中期考核电控视频.mp4` + 技术说明 README |
| 视觉 | `中期考核_视觉/`：任务一/2/3/4 的 Word 文档、视频 / 图片；`vision_cpp` 题 3/4 代码；README；`仿真环境.md` |

## 3. 与仓库源文件的关系

- 机械总包内的 24 版模型已解压到 [`../机械/拾取车_24版/`](../机械/拾取车_24版/README.md)，与该内层 zip 逐文件一致（已验证 81 个 CAD 文件）。
- 机械最终总包内的 24 版模型与 `01_机械/01_兑矿车/` 设计源文件仍有差异；提交以**最终总包内的 24 版模型**为准，仓库未用最终包覆盖设计源文件。
- 电控 / 视觉总包以仓库现有材料打包，仍以各自源码目录为准。

## 4. 提交状态

- 官方硬性提交内容已覆盖：机械模型 + 结构说明；电控视频 + 技术文档 + 代码；视觉视频 + 技术文档 + 代码。
- `README_提交说明.md` 是队内整理建议，不是官方硬性要求；如官网要求封面说明，再按官网模板补。
- **官网提交回执仍待归档**；如果三个方向已提交，把回执截图 / 邮件放到 `00_赛事流程/01_中期考核/提交回执/` 或 `06_提交物/中期考核/回执/`。
