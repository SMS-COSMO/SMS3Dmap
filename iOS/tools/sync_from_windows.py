from __future__ import annotations

import argparse
import shutil
import subprocess
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SOURCE = Path(r"C:\project\Visual_Studio\深中3D导航地图")

SOURCE_FILES = (
    "SMS3Dmap.cpp",
    "renderAPI.h",
    "world_data.h",
    "NAVIGATION.h",
    "MVP.h",
    "concurrency.h",
    "upgraded_list.h",
    "smol-atlas.cpp",
    "smol-atlas.h",
    "lz4.c",
    "lz4.h",
    "stb_image.h",
)
COMMON_FILES = (
    "bimap.hpp",
    "json.hpp",
    "solar_track.cpp",
    "solar_track.hpp",
    "SolTrack.c",
    "SolTrack.h",
)
RESOURCE_DIRS = ("shaders", "textures", "region")
RESOURCE_FILES = (
    "location.txt",
    "location_anchors.json",
    "preload_chars.txt",
)
TEXT_SUFFIXES = {
    ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx",
    ".frag", ".vert", ".json", ".txt",
}


def decode_text(data: bytes) -> str:
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return data.decode("gb18030")


def copy_file(source: Path, destination: Path, dry_run: bool) -> None:
    print(f"{source} -> {destination}")
    if dry_run:
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    if source.suffix.lower() in TEXT_SUFFIXES:
        text = decode_text(source.read_bytes()).replace("\r\n", "\n").replace("\r", "\n")
        destination.write_text(text, encoding="utf-8", newline="\n")
    else:
        shutil.copy2(source, destination)


def copy_tree(source: Path, destination: Path, dry_run: bool) -> None:
    for path in sorted(source.rglob("*")):
        if path.is_file():
            copy_file(path, destination / path.relative_to(source), dry_run)


def main() -> int:
    parser = argparse.ArgumentParser(description="同步 SMS3Dmap Windows 源码与资源到 iOS 工程")
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE, help="Visual Studio 解决方案目录")
    parser.add_argument("--dry-run", action="store_true", help="仅显示将复制的文件")
    args = parser.parse_args()

    engine_source = args.source / "SMS3Dmap"
    common_source = args.source / "include"
    shared = PROJECT_ROOT / "Shared"
    resources = PROJECT_ROOT / "Resources"

    required = [engine_source / name for name in SOURCE_FILES + RESOURCE_FILES]
    required += [common_source / name for name in COMMON_FILES]
    required += [engine_source / name for name in RESOURCE_DIRS]
    required += [engine_source / "third_party" / "lzma"]
    missing = [str(path) for path in required if not path.exists()]
    if missing:
        for path in missing:
            print(f"缺少源文件: {path}")
        return 1

    for name in SOURCE_FILES:
        copy_file(engine_source / name, shared / name, args.dry_run)
    for name in COMMON_FILES:
        copy_file(common_source / name, shared / name, args.dry_run)
    copy_tree(engine_source / "third_party" / "lzma", shared / "third_party" / "lzma", args.dry_run)

    for name in RESOURCE_DIRS:
        if name == "shaders":
            # Keep the lab shaders. The upstream face pass is the in-app Classic option.
            for shader in sorted((engine_source / name).iterdir()):
                if not shader.is_file() or shader.stem.startswith("Campus"):
                    continue
                out = "Classic" + shader.suffix if shader.stem == "3DFace" else shader.name
                copy_file(shader, resources / name / out, args.dry_run)
        else:
            copy_tree(engine_source / name, resources / name, args.dry_run)
    for name in RESOURCE_FILES:
        copy_file(engine_source / name, resources / name, args.dry_run)
    copy_file(engine_source / "freetype" / "simhei.ttf", resources / "freetype" / "simhei.ttf", args.dry_run)
    for obsolete in (resources / "player_data.json", resources / "freetype" / "font.ttf"):
        if not args.dry_run and obsolete.exists():
            obsolete.unlink()

    if not args.dry_run:
        patch = PROJECT_ROOT / "tools" / "patches" / "ios-engine.patch"
        result = subprocess.run(
            ["git", "-c", "core.autocrlf=false", "apply", "--whitespace=nowarn", str(patch)],
            cwd=PROJECT_ROOT,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        if result.returncode:
            print(result.stdout)
            print("iOS 引擎补丁应用失败，请检查上游源码是否发生变化。")
            return result.returncode

    print("同步完成。地图改变后请按 README.md 重新生成光照与植被。" if not args.dry_run else "检查完成，未写入文件。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
