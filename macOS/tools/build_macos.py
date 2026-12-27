from __future__ import annotations

import argparse
import concurrent.futures
import os
import plistlib
import shutil
import struct
import subprocess
import sys
from pathlib import Path

from sources import ENGINE_C, ENGINE_CPP, FREETYPE_C

ROOT = Path(__file__).resolve().parents[1]
NATIVE_CPP = ["macOS/MacAppDelegate.mm", "macOS/MacOpenGLView.mm", "macOS/PlatformBridge.mm"]
NATIVE_C = ["macOS/main.m"]


def run(command: list[str], env: dict[str, str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        text=True, encoding="utf-8", errors="replace")


def main() -> int:
    parser = argparse.ArgumentParser(description="在 Windows 上交叉编译 SMS3Dmap macOS 应用")
    parser.add_argument("--arch", choices=("arm64", "x86_64"), default="arm64")
    parser.add_argument("--configuration", choices=("Debug", "Release"), default="Release")
    parser.add_argument("--sdk", type=Path, default=ROOT / ".tools" / "MacOSX11.3.sdk")
    parser.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args()

    zig = ROOT / ".tools" / "zig-x86_64-windows-0.14.1" / "zig.exe"
    sdk = args.sdk.resolve()
    if not zig.is_file() or not sdk.is_dir():
        print("请先安装 Zig 0.14.1 并准备 MacOSX SDK。", file=sys.stderr)
        return 2
    overlay = ROOT / "build" / f"macos-sdk-overlay-{args.arch}"
    prepared = subprocess.run([sys.executable, str(ROOT / "tools" / "prepare_sdk_overlay.py"), str(sdk), str(overlay)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if prepared.returncode:
        sys.stdout.buffer.write(prepared.stdout)
        return prepared.returncode
    (overlay / "usr" / "lib").mkdir(parents=True, exist_ok=True)

    target = f"{'aarch64' if args.arch == 'arm64' else 'x86_64'}-macos.12.0"
    toolchain = Path(r"D:\app\ios-toolchain")
    work = toolchain / "cache" / "local" / f"SMS3Dmap-macOS-{args.arch}-{args.configuration}"
    objects = work / "obj"
    objects.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["ZIG_GLOBAL_CACHE_DIR"] = str(toolchain / "cache" / "global")
    env["ZIG_LOCAL_CACHE_DIR"] = str(work / "zig-cache")
    optimization = ["-O0", "-g"] if args.configuration == "Debug" else ["-O2", "-DNDEBUG"]
    common = [
        "-target", target, "-mmacosx-version-min=12.0", *optimization,
        "-DSMS_MACOS=1", "-DGL_SILENCE_DEPRECATION=1",
        "-isysroot", str(sdk),
        "-isystem", str(zig.parent / "lib" / "include"),
        "-isystem", str(overlay / "usr" / "include"),
        "-isystem", str(sdk / "usr" / "include"),
        "-F" + str(sdk / "System" / "Library" / "Frameworks"),
        "-I" + str(ROOT / "Shared"), "-I" + str(ROOT / "macOS"),
        "-I" + str(ROOT / "Vendor" / "freetype" / "include"),
        "-Wno-deprecated-declarations", "-Wno-nullability-completeness",
    ]

    tasks: list[tuple[str, Path, Path, list[str]]] = []
    sdk_cxx: list[str] = []
    for relative in ENGINE_CPP:
        tasks.append(("c++", ROOT / relative, objects / Path(relative).with_suffix(".o"), ["-std=c++20", *sdk_cxx, "-fexceptions", "-Wno-unqualified-std-cast-call", "-Wno-switch"]))
    for relative in ENGINE_C:
        tasks.append(("cc", ROOT / relative, objects / Path(relative).with_suffix(".o"), ["-std=c11"]))
    for relative in NATIVE_CPP:
        tasks.append(("c++", ROOT / relative, objects / Path(relative).with_suffix(".o"), ["-std=c++20", *sdk_cxx, "-fobjc-arc", "-fexceptions"]))
    for relative in NATIVE_C:
        tasks.append(("cc", ROOT / relative, objects / Path(relative).with_suffix(".o"), ["-fobjc-arc"]))
    for relative in FREETYPE_C:
        tasks.append(("cc", ROOT / "Vendor" / "freetype" / relative, objects / "freetype" / Path(relative).with_suffix(".o"), ["-std=c11", "-DFT2_BUILD_LIBRARY", "-fvisibility=hidden"]))

    def compile_task(task: tuple[str, Path, Path, list[str]]) -> str:
        language, source, output, flags = task
        output.parent.mkdir(parents=True, exist_ok=True)
        command = [str(zig), language, *flags, *common, "-c", str(source), "-o", str(output)]
        result = run(command, env)
        if result.returncode:
            return f"编译失败：{source}\n{result.stdout}"
        print(f"  已编译 {source.relative_to(ROOT)}")
        return ""

    print(f"开始编译 macOS {args.arch}（{args.configuration}）")
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as executor:
        errors = [error for error in executor.map(compile_task, tasks) if error]
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    if args.compile_only:
        print(f"编译完成：{objects}")
        return 0

    executable = work / "SMS3Dmap-macOS"
    command = [str(zig), "c++", "-target", target, "-mmacosx-version-min=12.0", "-isysroot", str(sdk)]
    command += ["-L" + str(overlay / "usr" / "lib"), "-L" + str(sdk / "usr" / "lib"), "-F" + str(sdk / "System" / "Library" / "Frameworks")]
    command += [str(output) for _, _, output, _ in tasks]
    for framework in ("Cocoa", "OpenGL", "CoreLocation", "CoreFoundation"):
        command += ["-framework", framework]
    command += [str(sdk / "usr" / "lib" / "libobjc.A.tbd"), "-liconv", "-lz", "-o", str(executable)]
    linked = run(command, env)
    if linked.returncode:
        print(linked.stdout, file=sys.stderr)
        return linked.returncode

    data = executable.read_bytes()
    magic, cpu, _, _, ncmds, _, _, _ = struct.unpack("<IiiIIIII", data[:32])
    expected_cpu = 0x0100000C if args.arch == "arm64" else 0x01000007
    if magic != 0xFEEDFACF or cpu != expected_cpu:
        print("macOS Mach-O 架构校验失败", file=sys.stderr)
        return 1
    offset = 32
    minimum = None
    for _ in range(ncmds):
        load_command, size = struct.unpack("<II", data[offset:offset + 8])
        if load_command == 0x32:
            _, minimum, _ = struct.unpack("<III", data[offset + 8:offset + 20])
            break
        offset += size
    if minimum != 0x000C0000:
        print(f"macOS 最低版本不是 12.0：{minimum}", file=sys.stderr)
        return 1

    app = ROOT / "build" / f"macOS-{args.arch}" / "SMS3Dmap-macOS.app"
    if app.exists():
        shutil.rmtree(app)
    contents = app / "Contents"
    (contents / "MacOS").mkdir(parents=True)
    shutil.copy2(executable, contents / "MacOS" / "SMS3Dmap-macOS")
    shutil.copy2(ROOT / "macOS" / "Info.plist", contents / "Info.plist")
    shutil.copytree(ROOT / "Resources", contents / "Resources" / "Resources", dirs_exist_ok=True)
    with (contents / "Info.plist").open("rb") as stream:
        info = plistlib.load(stream)
    if info["CFBundleExecutable"] != "SMS3Dmap-macOS":
        print("macOS Info.plist 可执行文件配置错误", file=sys.stderr)
        return 1
    print(f"macOS {args.arch} 未签名应用构建完成：{app}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
