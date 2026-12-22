#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""copy_to_android.py —— 把 VS(SMS3Dmap) 的代码/资源同步到 Android 工程

用法:
    python copy_to_android.py                  # 只同步默认的三个源文件
    python copy_to_android.py NAVIGATION.h shaders region
    python copy_to_android.py --dry-run shaders
    python copy_to_android.py --help

默认同步（每次都会做）:
    world_data.h / renderAPI.h / SMS3Dmap.cpp
        从 VS 工程根目录读到 app/src/main/cpp，并把 GBK 转成 UTF-8

额外参数（每个都是相对 VS SMS3Dmap 工程根目录的路径）:
    * 源码文件（.h/.hpp/.hxx/.cpp/.c/.cc/.cxx）：复制到 app/src/main/cpp，GBK -> UTF-8
    * 资源（shaders/ textures/ region/ freetype/ 以及 location.txt、preload_chars.txt）：
      复制到 app/src/main/assets，二进制原样复制
    * 目录：递归复制其中所有文件，强制覆盖（目录本身按上面的规则决定落在 cpp 还是 assets）

说明:
    * 脚本不会修改 gradle / CMakeLists 等任何项目配置；
    * 运行前请关闭 Android Studio（脚本只做文件复制，被占用时会报错）；
    * 中文路径、GBK/UTF-8 混用都能处理：能按 UTF-8 解码的按 UTF-8 处理，否则按 GB18030 解码。
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys

DEFAULT_VS_ROOT = r"C:\project\Visual_Studio\深中3D导航地图\SMS3Dmap"
DEFAULT_ANDROID_MAIN = r"C:\project\Android_Studio\SMS3Dmap\app\src\main"

DEFAULT_SOURCES = ("world_data.h", "renderAPI.h", "SMS3Dmap.cpp")

# 需要转成 UTF-8 的源码后缀
TEXT_SUFFIXES = {".h", ".hpp", ".hxx", ".hh", ".c", ".cc", ".cpp", ".cxx"}

# 这些顶层目录/文件属于 Android 的 assets
ASSET_DIRS = {"shaders", "textures", "region", "freetype"}
ASSET_FILES = {"location.txt", "preload_chars.txt"}


def decode_source(data: bytes) -> str:
    """优先按 UTF-8 解码；失败则按 GB18030（兼容 GBK）解码。"""
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return data.decode("gb18030")


def is_asset_path(rel: str) -> bool:
    rel = rel.replace("\\", "/")
    top = rel.split("/", 1)[0].lower()
    return top in ASSET_DIRS or rel.lower() in ASSET_FILES


def target_path(android_main: str, rel: str) -> str:
    rel = rel.replace("\\", "/")
    base = os.path.join(android_main, "assets" if is_asset_path(rel) else "cpp")
    return os.path.join(base, *rel.split("/"))


def copy_file(src: str, dst: str, dry_run: bool, stats: dict) -> None:
    rel_ext = os.path.splitext(src)[1].lower()
    os.makedirs(os.path.dirname(dst), exist_ok=True) if not dry_run else None
    if rel_ext in TEXT_SUFFIXES:
        raw = open(src, "rb").read()
        text = decode_source(raw)
        out = text.encode("utf-8")
        if not dry_run:
            with open(dst, "wb") as f:
                f.write(out)
        stats["text"] += 1
        print(f"  [utf8] {src}\n      -> {dst}  ({len(raw)} -> {len(out)} 字节)")
    else:
        if not dry_run:
            with open(src, "rb") as fi, open(dst, "wb") as fo:
                fo.write(fi.read())
        stats["binary"] += 1
        print(f"  [bin ] {src}\n      -> {dst}")


def copy_item(vs_root: str, android_main: str, rel: str, dry_run: bool, stats: dict) -> bool:
    src = os.path.join(vs_root, *rel.replace("\\", "/").split("/"))
    if not os.path.exists(src):
        print(f"  [跳过] 不存在: {src}")
        stats["missing"] += 1
        return False

    if os.path.isfile(src):
        dst = target_path(android_main, rel)
        copy_file(src, dst, dry_run, stats)
        return True

    # 目录：递归复制，强制覆盖
    for root, _dirs, files in os.walk(src):
        for name in files:
            sp = os.path.join(root, name)
            r = os.path.relpath(sp, vs_root).replace("\\", "/")
            dp = target_path(android_main, r)
            copy_file(sp, dp, dry_run, stats)
    return True


def setup_console() -> None:
    """Windows 控制台默认是 GBK 代码页，切到 UTF-8 并让 Python 用 UTF-8 输出，避免中文乱码。"""
    if os.name != "nt":
        return
    try:
        subprocess.run(["chcp", "65001"], shell=True, capture_output=True, timeout=5,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    except Exception:
        pass
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass


def android_studio_running() -> bool:
    try:
        out = subprocess.run(
            ["tasklist", "/FI", "IMAGENAME eq studio64.exe", "/NH"],
            capture_output=True, text=True, timeout=8,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        ).stdout or ""
        return "studio64.exe" in out.lower()
    except Exception:
        return False


def main() -> int:
    setup_console()
    parser = argparse.ArgumentParser(
        description="把 VS 端 SMS3Dmap 的源码/资源同步到 Android 工程（GBK -> UTF-8）",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="示例:\n  python copy_to_android.py\n  python copy_to_android.py NAVIGATION.h MVP.h\n  python copy_to_android.py shaders region\n",
    )
    parser.add_argument("paths", nargs="*", help="额外要同步的路径（相对 VS 的 SMS3Dmap 工程根目录）")
    parser.add_argument("--vs", default=DEFAULT_VS_ROOT, help="VS 的 SMS3Dmap 工程根目录")
    parser.add_argument("--android", default=DEFAULT_ANDROID_MAIN, help="Android 的 app/src/main 目录")
    parser.add_argument("--dry-run", action="store_true", help="只打印要做什么，不写文件")
    parser.add_argument("--force", action="store_true", help="即使检测到 Android Studio 在运行也继续")
    args = parser.parse_args()

    vs_root = os.path.abspath(args.vs)
    android_main = os.path.abspath(args.android)

    if not os.path.isdir(vs_root):
        print(f"[错误] VS 工程目录不存在: {vs_root}", file=sys.stderr)
        return 2
    if not os.path.isdir(android_main):
        print(f"[错误] Android main 目录不存在: {android_main}", file=sys.stderr)
        return 2
    if android_studio_running() and not args.force:
        print("[错误] 检测到 Android Studio 正在运行，请先关闭它（或加 --force 强制继续）", file=sys.stderr)
        return 3

    items = list(DEFAULT_SOURCES) + [p for p in args.paths if p.strip()]
    stats = {"text": 0, "binary": 0, "missing": 0}

    print(f"VS      : {vs_root}")
    print(f"Android : {android_main}")
    print(f"模式    : {'DRY-RUN（不写文件）' if args.dry_run else '实际复制'}\n")

    for rel in items:
        print(f"[同步] {rel}")
        copy_item(vs_root, android_main, rel, args.dry_run, stats)

    print("\n完成：源码/文本 {} 个（已转 UTF-8），二进制 {} 个，缺失 {} 个{}".format(
        stats["text"], stats["binary"], stats["missing"],
        "（dry-run，未写入）" if args.dry_run else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
