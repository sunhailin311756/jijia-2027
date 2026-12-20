#!/usr/bin/env python3
"""Repository health check for the 2027 ROBOMINI competition repo.

Checks:
- required files / directories exist
- every top-level numbered section has a README
- no forbidden build / installer / archive files
- no file larger than 50 MB
- no obvious secrets
- relative Markdown links resolve
- Git LFS patterns are present

Usage:
    python tools/check_repo.py
    python tools/check_repo.py --strict
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]

REQUIRED = [
    "README.md",
    "CONTRIBUTING.md",
    ".gitignore",
    ".gitattributes",
    "00_赛事流程/README.md",
    "00_赛事流程/赛事流程图.md",
    "00_赛事流程/01_中期考核/README.md",
    "00_赛事流程/01_中期考核/机械/README.md",
    "00_赛事流程/01_中期考核/电控/README.md",
    "00_赛事流程/01_中期考核/视觉/README.md",
    "00_赛事流程/01_中期考核/提交回执/README.md",
    "00_赛事流程/02_完整形态考核/README.md",
    "00_赛事流程/02_完整形态考核/照片/README.md",
    "00_赛事流程/02_完整形态考核/视频/README.md",
    "00_赛事流程/02_完整形态考核/验收清单/README.md",
    "00_赛事流程/03_场地热身赛/README.md",
    "00_赛事流程/03_场地热身赛/测试计划/README.md",
    "00_赛事流程/03_场地热身赛/问题清单/README.md",
    "00_赛事流程/03_场地热身赛/模拟比赛/README.md",
    "00_赛事流程/04_正式比赛/README.md",
    "00_赛事流程/04_正式比赛/检录/README.md",
    "00_赛事流程/04_正式比赛/路线申报/README.md",
    "00_赛事流程/04_正式比赛/比赛记录/README.md",
    "00_赛事流程/04_正式比赛/申诉/README.md",
    "00_赛事流程/05_赛后复盘与开源/README.md",
    "00_赛事流程/05_赛后复盘与开源/复盘/README.md",
    "docs/README.md",
    "docs/00_官方资料/README.md",
    "docs/01_规则速查.md",
    "docs/02_制作规范与检录.md",
    "docs/03_中期考核/README.md",
    "docs/03_中期考核/机械.md",
    "docs/03_中期考核/电控.md",
    "docs/03_中期考核/视觉.md",
    "docs/03_中期考核/进度矩阵.md",
    "docs/04_赛程与分工/官方赛程.md",
    "docs/04_赛程与分工/团队分工.md",
    "docs/05_开源与提交.md",
    "docs/06_新手指南.md",
    "01_机械/README.md",
    "01_机械/00_总体与接口/README.md",
    "01_机械/01_兑矿车/README.md",
    "01_机械/01_兑矿车/01_底盘/README.md",
    "01_机械/01_兑矿车/02_拾取与存储/README.md",
    "01_机械/01_兑矿车/03_存储和电路板/README.md",
    "01_机械/02_固定发射架/README.md",
    "01_机械/03_标准件与BOM/README.md",
    "01_机械/04_图纸与工艺/README.md",
    "01_机械/05_仿真与验证/README.md",
    "02_电控/README.md",
    "02_电控/01_硬件/README.md",
    "02_电控/02_固件/README.md",
    "02_电控/02_固件/01_遥控与协议/README.md",
    "02_电控/02_固件/02_串口与调试/README.md",
    "02_电控/02_固件/03_云台角度控制/README.md",
    "02_电控/02_固件/04_底盘速度控制/README.md",
    "02_电控/02_固件/05_远程控制小车/README.md",
    "03_视觉/README.md",
    "03_视觉/01_灯效识别/README.md",
    "03_视觉/02_相机采集/README.md",
    "03_视觉/03_位姿解算与瞄准/README.md",
    "03_视觉/04_仿真部署/README.md",
    "03_视觉/05_数据集与模型/README.md",
    "03_视觉/06_现场标定/README.md",
    "04_整机与测试/README.md",
    "04_整机与测试/01_接口/接口控制表.md",
    "04_整机与测试/02_测试/测试记录模板.md",
    "04_整机与测试/03_场地与检录/赛前检录清单.md",
    "04_整机与测试/04_比赛脚本/比赛流程.md",
    "05_赛事管理/README.md",
    "05_赛事管理/计划/README.md",
    "05_赛事管理/分工/RACI.md",
    "05_赛事管理/会议/README.md",
    "05_赛事管理/会议/模板_会议纪要.md",
    "05_赛事管理/周报/模板_周报.md",
    "05_赛事管理/采购与BOM/模板_BOM.md",
    "05_赛事管理/风险与变更/风险登记册.md",
    "05_赛事管理/决策/0001-得分路线.md",
    "06_提交物/README.md",
    "06_提交物/中期考核/README.md",
    "06_提交物/中期考核/机械/README.md",
    "06_提交物/中期考核/电控/README.md",
    "06_提交物/中期考核/视觉/README.md",
    "06_提交物/完整形态考核/README.md",
    "06_提交物/正式比赛/README.md",
    "07_归档/README.md",
    "tools/package_submission.py",
    ".github/workflows/repo-check.yml",
]

OFFICIAL_FILES = [
    "docs/00_官方资料/2027机甲杯-机器人对抗赛参赛手册.pdf",
    "docs/00_官方资料/01_规则手册_ROBOMINI2027_V1.0.pdf",
    "docs/00_官方资料/2027年机甲杯-机器人对抗赛制作规范.pdf",
    "docs/00_官方资料/2027年机甲杯-机器人对抗赛中期考核标准.pdf",
]

TOP_LEVEL_WITH_README = [
    "00_赛事流程",
    "01_机械",
    "02_电控",
    "03_视觉",
    "04_整机与测试",
    "05_赛事管理",
    "06_提交物",
    "07_归档",
    "docs",
]

FORBIDDEN_EXT = {
    ".exe", ".msi", ".iso", ".dmg", ".pkg", ".apk",
    ".zip", ".7z", ".rar", ".pyc", ".pyo",
    ".o", ".obj", ".elf", ".hex", ".bin", ".map",
}
# 最终提交 zip 保留在本地供队长取用，但被 .gitignore 忽略、不提交 Git。
# 仅允许这个目录下的 zip 通过本地 check_repo；其他位置仍按禁止文件处理。
ALLOWED_SUBMISSION_ZIP_DIRS = {
    "06_提交物/中期考核/中期考核总包",
}
FORBIDDEN_DIRS = {
    "__pycache__", ".pytest_cache", ".mypy_cache", ".ruff_cache",
    ".venv", "venv", "node_modules", "dist", "build",
}
MAX_MB = 50
TEXT_EXT = {
    ".md", ".txt", ".py", ".ps1", ".sh", ".c", ".h", ".cpp", ".hpp",
    ".yml", ".yaml", ".json", ".toml", ".ini", ".cfg", ".cmake",
}

SECRET_PATTERNS = [
    re.compile(r"gh[pousr]_[A-Za-z0-9]{20,}"),
    re.compile(r"github_pat_[A-Za-z0-9_]{20,}"),
    re.compile(r"AKIA[0-9A-Z]{16}"),
    re.compile(r"-----BEGIN (RSA |EC |OPENSSH )?PRIVATE KEY-----"),
]

LINK_RE = re.compile(r"!?\[[^\]]*\]\(([^)]+)\)")
FENCE_RE = re.compile(r"```.*?```", re.DOTALL)


def rel(path: Path) -> str:
    return path.relative_to(ROOT).as_posix()


def walk_files():
    for path in ROOT.rglob("*"):
        if not path.is_file():
            continue
        if any(part in FORBIDDEN_DIRS for part in path.parts):
            continue
        if ".git" in path.parts:
            continue
        yield path


def check_required(errors):
    for item in REQUIRED + OFFICIAL_FILES:
        if not (ROOT / item).exists():
            errors.append(f"缺少必需文件: {item}")
    for top in TOP_LEVEL_WITH_README:
        if not (ROOT / top / "README.md").exists():
            errors.append(f"顶层目录缺少 README: {top}/README.md")


def check_files(errors, warnings):
    for path in walk_files():
        r = rel(path)
        if path.suffix.lower() in FORBIDDEN_EXT:
            allowed_submission_zip = (
                path.suffix.lower() == ".zip"
                and any(r.startswith(d + "/") for d in ALLOWED_SUBMISSION_ZIP_DIRS)
            )
            if allowed_submission_zip:
                continue
            errors.append(f"禁止提交的文件类型: {r}")
        try:
            size_mb = path.stat().st_size / (1024 * 1024)
        except OSError:
            continue
        if size_mb > MAX_MB:
            errors.append(f"文件超过 {MAX_MB} MB: {r} ({size_mb:.1f} MB)")
        elif size_mb > 20:
            warnings.append(f"大文件（建议 LFS / 外链）: {r} ({size_mb:.1f} MB)")


def strip_code(text: str) -> str:
    return FENCE_RE.sub("", text)


def check_links(errors):
    for path in walk_files():
        if path.suffix.lower() != ".md":
            continue
        text = strip_code(path.read_text(encoding="utf-8", errors="ignore"))
        for m in LINK_RE.finditer(text):
            target = m.group(1).strip()
            if not target or target.startswith(("#", "http://", "https://", "mailto:", "tel:", "data:")):
                continue
            target = target.strip("<>").split("#", 1)[0].strip()
            if not target or "{{" in target or "TODO" in target:
                continue
            target = unquote(target).replace("\\", "/")
            if target.startswith("/"):
                resolved = ROOT / target.lstrip("/")
            else:
                resolved = (path.parent / target).resolve()
            if not resolved.exists():
                errors.append(f"坏链: {rel(path)} -> {m.group(1)}")


def check_secrets(errors):
    for path in walk_files():
        if path.suffix.lower() not in TEXT_EXT:
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for pattern in SECRET_PATTERNS:
            if pattern.search(text):
                errors.append(f"疑似密钥 / 私钥: {rel(path)}")
                break


def check_lfs(errors):
    p = ROOT / ".gitattributes"
    if not p.exists():
        errors.append("缺少 .gitattributes")
        return
    text = p.read_text(encoding="utf-8", errors="ignore")
    for ext in ("*.SLDPRT", "*.SLDASM", "*.step", "*.STL", "*.mp4", "*.onnx"):
        if ext not in text:
            errors.append(f".gitattributes 缺少 LFS 规则: {ext}")


def main() -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")

    parser = argparse.ArgumentParser(description="Check repository structure and hygiene.")
    parser.add_argument("--strict", action="store_true", help="把 warning 也当失败")
    args = parser.parse_args()

    errors: list[str] = []
    warnings: list[str] = []

    check_required(errors)
    check_files(errors, warnings)
    check_links(errors)
    check_secrets(errors)
    check_lfs(errors)

    if not (ROOT / "LICENSE").exists():
        warnings.append("没有 LICENSE（开源奖申报前需要确定许可证）")
    if not (ROOT / "docs/00_官方资料/SHA256SUMS.txt").exists():
        warnings.append("官方资料缺少 SHA256SUMS.txt")

    print("== repo check ==")
    print(f"root: {ROOT}")
    for w in warnings:
        print(f"[WARN] {w}")
    for e in errors:
        print(f"[FAIL] {e}")

    if errors or (args.strict and warnings):
        print(f"\n结果: 失败（{len(errors)} 个错误，{len(warnings)} 个警告）")
        return 1

    print(f"\n结果: 通过（{len(warnings)} 个警告）")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
