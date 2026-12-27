from __future__ import annotations

import argparse
import shutil
from pathlib import Path


def alias_target(path: Path, sdk: Path) -> Path | None:
    try:
        if not path.is_file() or path.stat().st_size > 256:
            return None
        text = path.read_bytes().decode("ascii").strip()
    except (OSError, UnicodeDecodeError):
        return None
    if not text or any(ch.isspace() for ch in text) or "\x00" in text:
        return None
    candidate = sdk / text.lstrip("/") if text.startswith("/") else path.parent / text
    candidate = candidate.resolve()
    try:
        candidate.relative_to(sdk.resolve())
    except ValueError:
        return None
    return candidate if candidate != path and candidate.is_file() else None


def main() -> int:
    parser = argparse.ArgumentParser(description="还原 Windows 解压后 Apple SDK 中以文本保存的符号链接")
    parser.add_argument("sdk", type=Path)
    parser.add_argument("overlay", type=Path)
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    overlay = args.overlay.resolve()
    copied = 0

    for path in sdk.rglob("*"):
        target = alias_target(path, sdk)
        if target is None:
            continue
        for _ in range(16):
            next_target = alias_target(target, sdk)
            if next_target is None:
                break
            target = next_target
        destination = overlay / path.relative_to(sdk)
        destination.parent.mkdir(parents=True, exist_ok=True)
        if not destination.exists() or destination.read_bytes() != target.read_bytes():
            shutil.copy2(target, destination)
            copied += 1

    print(f"SDK 覆盖层已就绪：{overlay}（本次更新 {copied} 个链接文件）")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
