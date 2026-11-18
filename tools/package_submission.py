#!/usr/bin/env python3
"""Package a submission folder into dist/ with a SHA256 manifest.

Usage:
    python tools/package_submission.py --stage 中期考核 --direction 机械
    python tools/package_submission.py --stage 中期考核 --direction 电控 --date 20261218

The source folder is 06_提交物/<stage>/<direction>/.
Output: dist/<date>_<stage>_<direction>.zip and .sha256.
"""

from __future__ import annotations

import argparse
import hashlib
import sys
import zipfile
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STAGES = ["中期考核", "完整形态考核", "正式比赛"]
DIRECTIONS = ["机械", "电控", "视觉"]


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")

    parser = argparse.ArgumentParser(description="Package a competition submission folder.")
    parser.add_argument("--stage", required=True, choices=STAGES)
    parser.add_argument("--direction", required=True, choices=DIRECTIONS)
    parser.add_argument("--date", default=date.today().strftime("%Y%m%d"))
    parser.add_argument("--out", default="dist")
    parser.add_argument("--strict", action="store_true", help="缺少 README 以外的实质文件时失败")
    args = parser.parse_args()

    src = ROOT / "06_提交物" / args.stage / args.direction
    if not src.is_dir():
        print(f"[FAIL] 源目录不存在: {src}")
        return 1

    files = sorted(
        p for p in src.rglob("*")
        if p.is_file() and p.name != ".gitkeep" and not p.name.startswith(".")
    )
    if not files:
        print(f"[FAIL] 目录为空: {src}")
        return 1

    substantive = [p for p in files if p.name != "README.md"]
    if args.strict and not substantive:
        print("[FAIL] 只有 README.md，没有实际提交物（--strict）")
        return 1

    out_dir = ROOT / args.out
    out_dir.mkdir(parents=True, exist_ok=True)
    zip_path = out_dir / f"{args.date}_{args.stage}_{args.direction}.zip"

    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for p in files:
            zf.write(p, p.relative_to(src).as_posix())

    digest = sha256(zip_path)
    manifest = out_dir / f"{zip_path.stem}.sha256"
    manifest.write_text(f"{digest}  {zip_path.name}\n", encoding="utf-8")

    size_mb = zip_path.stat().st_size / (1024 * 1024)
    print(f"[OK] {zip_path.relative_to(ROOT).as_posix()}  ({len(files)} files, {size_mb:.2f} MB)")
    print(f"[OK] {manifest.relative_to(ROOT).as_posix()}")
    print(f"SHA256 {digest}")
    if not substantive:
        print("[WARN] 只有 README.md；正式提交前请放入实际交付物")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
