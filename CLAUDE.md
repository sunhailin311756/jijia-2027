# CLAUDE.md

This is the 2027 机甲杯 / ROBOMINI robot competition repository. When working in this repo:

## Read first

1. `00_赛事流程/README.md` — current stage, entry/exit gates, where each stage's deliverables live.
2. `docs/06_新手指南.md` — Git workflow, submission rules, file formats, common pitfalls.
3. The relevant direction README: `01_机械/`, `02_电控/`, `03_视觉/`, `04_整机与测试/`.

## Rules

- **Official documents are read-only.** Do not edit files in `docs/00_官方资料/`; they are the组委会 PDFs. If a new version arrives, add it and update the index/checksums.
- **Do not change the top-level structure** (the `00_赛事流程` stage spine and the direction workstreams) without an explicit user request.
- **Do not invent official rules / limits.** If the official PDF does not state a file size, video length, or format, label it as a recommendation and tell the user to confirm on the submission page.
- Keep the repo's language Chinese for docs; use the existing naming and relative-link style.
- Do not commit `*.zip`, `*.exe`, build artifacts, `dist/`, `__pycache__`, secrets, API keys, or raw datasets.
- CAD / video / model weights must use Git LFS (`.gitattributes` is already configured).
- Before finishing any edit, run `python tools/check_repo.py` and fix broken links or missing files.
- If you add a file, put it in the right stage/direction directory; do not dump files at the repo root.
- **设计 / 选型文档一律进仓库**：选型、校核、方案类文档写进本仓库对应方向目录（如 `01_机械/...`），不要留在仓库外的 `正式比赛/` 工作区。

## Useful commands

```powershell
python tools/check_repo.py
python tools/package_submission.py --stage 中期考核 --direction 机械
```
