"""Verify the unsigned Windows build, including the archived files and permissions."""
from __future__ import annotations

import argparse
import hashlib
import json
import plistlib
import struct
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PREFIX = "Payload/SMS3Dmap.app/"
MAP_DIR = "MapData"


def ipa_name() -> str:
    version = plistlib.loads((ROOT / "iOS/Info.plist").read_bytes())["CFBundleVersion"]
    return f"SMS3Dmap-B{version}-unsigned.ipa"


def verify_macho(data: bytes) -> list[str]:
    magic, cpu, _, kind, count, size = struct.unpack_from("<6I", data)
    if (magic, cpu, kind) != (0xFEEDFACF, 0x0100000C, 2):
        raise ValueError("需要 arm64 Mach-O 应用程序")
    offset = 32
    deps = []
    target = None
    entry = None
    for _ in range(count):
        cmd, length = struct.unpack_from("<II", data, offset)
        if length < 8 or offset + length > len(data):
            raise ValueError("Mach-O 加载命令损坏")
        if cmd == 0x32:  # LC_BUILD_VERSION
            target = struct.unpack_from("<II", data, offset + 8)
        if cmd == 0x80000028:  # LC_MAIN
            entry = struct.unpack_from("<Q", data, offset + 8)[0]
        if cmd in (0xC, 0x80000018, 0x8000001F, 0x80000023):
            pos = struct.unpack_from("<I", data, offset + 8)[0]
            name = data[offset + pos:offset + length].split(b"\0", 1)[0].decode()
            if not name.startswith(("/System/Library/Frameworks/", "/usr/lib/")):
                raise ValueError(f"需要核实非系统库 {name}")
            deps.append(name)
        offset += length
    if offset != size + 32 or not entry or not offset <= entry < len(data):
        raise ValueError("缺失或无效的程序入口")
    if target != (2, 0x000D0000):
        raise ValueError(f"目标必须为 iOS 13.0 真机，实际为 {target}")
    return deps


def verify_ipa(path: Path) -> str:
    with zipfile.ZipFile(path) as archive:
        names = archive.namelist()
        if len(set(names)) != len(names) or any(not n.startswith(PREFIX) or ".." in n.split("/") for n in names):
            raise ValueError("IPA 目录结构无效或有重复项")
        # 读出全部条目时 zipfile 逐个验证 CRC。
        files = {n[len(PREFIX):]: archive.read(n) for n in names}
        # CFBundle detects older bundle layouts by directory name, before reading Info.plist.
        for name in files:
            if name.split("/", 1)[0].casefold() in {"resources", "contents", "support files"}:
                raise ValueError(f"iOS 应用顶层不能使用保留目录 {name.split('/')[0]}")
        info = plistlib.loads(files["Info.plist"])
        source_info = plistlib.loads((ROOT / "iOS/Info.plist").read_bytes())
        for key in ("CFBundleIdentifier", "CFBundleVersion", "CFBundleShortVersionString"):
            if not info.get(key) or info[key] != source_info[key]:
                raise ValueError(f"缺少应用标识或版本不符 {key}")
        if (info["CFBundleExecutable"], info["CFBundlePackageType"], info["MinimumOSVersion"],
                info["UIDeviceFamily"], info["CFBundleSupportedPlatforms"]) != (
                "SMS3Dmap", "APPL", "13.0", [1, 2], ["iPhoneOS"]):
            raise ValueError("应用配置与目标不符")
        executable = archive.getinfo(PREFIX + "SMS3Dmap")
        if executable.create_system != 3 or (executable.external_attr >> 16) != 0o100755:
            raise ValueError("主程序缺少 Unix 0755 可执行权限")
        deps = verify_macho(files["SMS3Dmap"])
        for size, pixels in [("60@2x", 120), ("60@3x", 180), ("76", 76), ("76@2x", 152), ("83.5@2x", 167)]:
            icon = files[f"AppIcon-{size}.png"]
            if icon[:8] != b"\x89PNG\r\n\x1a\n" or struct.unpack_from(">II", icon, 16) != (pixels, pixels):
                raise ValueError(f"图标尺寸错误 {size}")
        src = ROOT / "Resources"
        assets = {n[len(MAP_DIR)+1:]: data for n, data in files.items() if n.startswith(MAP_DIR + "/")}
        resources = {p.relative_to(src).as_posix(): p for p in src.rglob("*") if p.is_file()}
        if assets.keys() != resources.keys():
            raise ValueError("包内资源清单与项目不一致")
        for name, source in resources.items():
            if not assets[name] or assets[name] != source.read_bytes():
                raise ValueError(f"包内文件为空或与项目不一致 {name}")
        for part in ("region/", "textures/block/", "textures/ui/", "shaders/"):
            if not any(n.startswith(part) for n in resources):
                raise ValueError(f"缺少资源目录 {part}")
        for item in ("freetype/simhei.ttf", "location.txt", "preload_chars.txt"):
            if item not in resources:
                raise ValueError(f"缺少资源 {item}")
        if not json.loads(assets["location_anchors.json"]) or "player_data.json" in assets:
            raise ValueError("定位锚点为空或包含个人存档")
    return (f"{info['CFBundleDisplayName']} {info['CFBundleShortVersionString']} B{info['CFBundleVersion']} "
            f"{info['CFBundleIdentifier']} "
            f"arm64 iOS 13.0+，{len(deps)} 个系统依赖，{len(resources)} 个资源，{len(files)} 个文件\n"
            f"SHA-256 {hashlib.sha256(path.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("ipa", type=Path, nargs="?", default=ROOT / "build" / ipa_name())
    print(verify_ipa(parser.parse_args().ipa))
