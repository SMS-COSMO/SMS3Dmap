from __future__ import annotations

import argparse
import concurrent.futures
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

from verify_ipa import MAP_DIR, ipa_name, verify_ipa, verify_macho

PROJECT_ROOT = Path(__file__).resolve().parents[1]
LOCAL_TOOLS = PROJECT_ROOT / ".tools"
DEFAULT_TOOLCHAIN = Path(os.environ.get("IOS_TOOLCHAIN", r"D:\app\ios-toolchain"))

ENGINE_CPP = ["Shared/SMS3Dmap.cpp", "Shared/smol-atlas.cpp", "Shared/solar_track.cpp"]
ENGINE_C = ["Shared/SolTrack.c", "Shared/lz4.c", "Shared/third_party/lzma/LzmaDec.c"]
NATIVE_C = ["iOS/main.m", "iOS/AppDelegate.m"]
NATIVE_CPP = ["iOS/GameViewController.mm", "iOS/PlatformBridge.mm"]
FREETYPE_C = [
    "src/autofit/autofit.c",
    "src/base/ftbase.c",
    "src/base/ftbbox.c",
    "src/base/ftbdf.c",
    "src/base/ftbitmap.c",
    "src/base/ftcid.c",
    "src/base/ftfstype.c",
    "src/base/ftgasp.c",
    "src/base/ftglyph.c",
    "src/base/ftgxval.c",
    "src/base/ftinit.c",
    "src/base/ftmm.c",
    "src/base/ftotval.c",
    "src/base/ftpatent.c",
    "src/base/ftpfr.c",
    "src/base/ftstroke.c",
    "src/base/ftsynth.c",
    "src/base/fttype1.c",
    "src/base/ftwinfnt.c",
    "src/base/ftsystem.c",
    "src/base/ftdebug.c",
    "src/bdf/bdf.c",
    "src/bzip2/ftbzip2.c",
    "src/cache/ftcache.c",
    "src/cff/cff.c",
    "src/cid/type1cid.c",
    "src/gzip/ftgzip.c",
    "src/lzw/ftlzw.c",
    "src/pcf/pcf.c",
    "src/pfr/pfr.c",
    "src/psaux/psaux.c",
    "src/pshinter/pshinter.c",
    "src/psnames/psnames.c",
    "src/raster/raster.c",
    "src/sdf/sdf.c",
    "src/sfnt/sfnt.c",
    "src/smooth/smooth.c",
    "src/svg/svg.c",
    "src/truetype/truetype.c",
    "src/type1/type1.c",
    "src/type42/type42.c",
    "src/winfonts/winfnt.c",
]
FRAMEWORKS = (
    "UIKit", "Foundation", "GLKit", "OpenGLES", "QuartzCore",
    "CoreLocation", "CoreGraphics", "CoreFoundation",
)


def run(command: list[str], env: dict[str, str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
    )


def main() -> int:
    parser = argparse.ArgumentParser(description="在 Windows 上使用 Zig 和 iPhoneOS SDK 构建 SMS3Dmap")
    parser.add_argument("--toolchain", type=Path, default=DEFAULT_TOOLCHAIN)
    parser.add_argument("--linker", type=Path, help="指定支持 iOS 的 LLVM ld64.lld.exe")
    parser.add_argument("--configuration", choices=("Debug", "Release"), default="Release")
    parser.add_argument("--work-dir", type=Path, help="编译中间产物目录")
    parser.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument("--compile-only", action="store_true", help="只编译，不链接和打包")
    args = parser.parse_args()

    toolchain = args.toolchain.resolve()
    linker = args.linker or toolchain / "llvm-20.1.8" / "ld64.lld.exe"
    fallback_zig = PROJECT_ROOT / ".tools" / "zig-x86_64-windows-0.14.1" / "zig.exe"
    zig = fallback_zig if fallback_zig.is_file() else toolchain / "zig" / "zig-x86_64-windows-0.17.1" / "zig.exe"
    sdks = sorted((toolchain / "sdk").glob("iPhoneOS*.sdk"))
    if not zig.is_file() or not sdks or (not args.compile_only and not linker.is_file()):
        print(f"工具链不完整：{toolchain}。请检查 --toolchain 和 --linker 或运行 tools/install_zig_0_14_1.py 和 tools/install_ios_tools.py。", file=sys.stderr)
        return 2
    sdk = sdks[-1].resolve()
    build = PROJECT_ROOT / "build"
    overlay = build / "sdk-overlay"
    work = (args.work_dir or toolchain / "cache" / "local" / f"SMS3Dmap-Vista10-{args.configuration}").resolve()
    objects_dir = work / "obj"
    objects_dir.mkdir(parents=True, exist_ok=True)
    build.mkdir(exist_ok=True)

    overlay_result = subprocess.run(
        [sys.executable, str(PROJECT_ROOT / "tools" / "prepare_sdk_overlay.py"), str(sdk), str(overlay)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if overlay_result.returncode:
        print(overlay_result.stdout)
        return overlay_result.returncode

    env = os.environ.copy()
    env["ZIG_GLOBAL_CACHE_DIR"] = str(toolchain / "cache" / "global")
    env["ZIG_LOCAL_CACHE_DIR"] = str(work / "zig-cache")
    optimization = ["-O0", "-g"] if args.configuration == "Debug" else ["-O2", "-g0", "-DNDEBUG"]
    common = [
        "-target", "aarch64-ios.13.0",
        "-miphoneos-version-min=13.0",
        *optimization,
        "-DSMS_IOS=1",
        "-DLZ4_HEAPMODE=1",
        "-DGLES_SILENCE_DEPRECATION=1",
        "-isysroot", str(sdk),
        "-isystem", str(zig.parent / "lib" / "include"),
        "-isystem", str(overlay / "usr" / "include"),
        "-isystem", str(sdk / "usr" / "include"),
        "-F" + str(sdk / "System" / "Library" / "Frameworks"),
        "-I" + str(PROJECT_ROOT / "Shared"),
        "-I" + str(PROJECT_ROOT / "iOS"),
        "-I" + str(PROJECT_ROOT / "Vendor" / "freetype" / "include"),
        "-Wno-deprecated-declarations",
        "-Wno-nullability-completeness",
        "-Wno-nullability-completeness-on-arrays",
    ]

    tasks: list[tuple[str, Path, Path, list[str]]] = []
    for relative in ENGINE_CPP:
        source = PROJECT_ROOT / relative
        output = objects_dir / Path(relative).with_suffix(".o")
        flags = ["-std=c++20", "-fexceptions", "-Wno-unqualified-std-cast-call", "-Wno-switch",
                 "-Wframe-larger-than=65536", "-Werror=frame-larger-than"]
        tasks.append(("c++", source, output, flags))
    for relative in ENGINE_C:
        source = PROJECT_ROOT / relative
        output = objects_dir / Path(relative).with_suffix(".o")
        tasks.append(("cc", source, output, ["-std=c11"]))
    for relative in NATIVE_CPP:
        source = PROJECT_ROOT / relative
        output = objects_dir / Path(relative).with_suffix(".o")
        tasks.append(("c++", source, output, ["-std=c++20", "-fobjc-arc", "-fexceptions"]))
    for relative in NATIVE_C:
        source = PROJECT_ROOT / relative
        output = objects_dir / Path(relative).with_suffix(".o")
        tasks.append(("cc", source, output, ["-fobjc-arc"]))
    for relative in FREETYPE_C:
        source = PROJECT_ROOT / "Vendor" / "freetype" / relative
        output = objects_dir / "freetype" / Path(relative).with_suffix(".o")
        tasks.append(("cc", source, output, ["-std=c11", "-DFT2_BUILD_LIBRARY", "-fvisibility=hidden"]))

    missing = [str(source) for _, source, _, _ in tasks if not source.is_file()]
    if missing:
        print("缺少构建源文件：\n" + "\n".join(missing), file=sys.stderr)
        return 2

    def compile_task(task: tuple[str, Path, Path, list[str]]) -> tuple[str, str]:
        language, source, output, flags = task
        output.parent.mkdir(parents=True, exist_ok=True)
        # Zig 默认假设目标系统有最新的 libc++。按 iOS 部署版本启用可用性检查。
        cpp_flags = ["-U_LIBCPP_HAS_NO_VENDOR_AVAILABILITY_ANNOTATIONS"] if language == "c++" else []
        command = [str(zig), language, *common, *cpp_flags, *flags, "-c", str(source), "-o", str(output)]
        result = run(command, env)
        label = str(source.relative_to(PROJECT_ROOT))
        if result.returncode:
            return label, f"编译失败：{label}\n命令：{' '.join(command)}\n{result.stdout}"
        return label, ""

    print(f"开始编译 {len(tasks)} 个源文件（{args.configuration}，{args.jobs} 并发）")
    failures: list[str] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as executor:
        for label, error in executor.map(compile_task, tasks):
            if error:
                failures.append(error)
                print(error, file=sys.stderr)
            else:
                print(f"  已编译 {label}")
    if failures:
        return 1
    if args.compile_only:
        print(f"编译完成：{objects_dir}")
        return 0

    executable = work / "SMS3Dmap"
    # Zig 的 Mach-O 链接器在本工程中会报告 relocation Overflow。
    sdk_version = plistlib.loads((sdk / "SDKSettings.plist").read_bytes())["Version"]
    link = [str(linker.resolve()), "-arch", "arm64", "-platform_version", "ios", "13.0",
            sdk_version, "-syslibroot", str(sdk), "-no_adhoc_codesign", "-dead_strip"]
    if args.configuration == "Release":
        link += ["-S"]
    link += ["-L" + str(overlay / "usr" / "lib"), "-L" + str(sdk / "usr" / "lib")]
    link += ["-F" + str(sdk / "System" / "Library" / "Frameworks")]
    link += [str(output) for _, _, output, _ in tasks]
    for framework in FRAMEWORKS:
        link += ["-framework", framework]
    link += ["-lSystem", "-lc++.1", "-lc++abi", "-lobjc.A", "-liconv", "-lz", "-o", str(executable)]
    print("开始链接 arm64 iOS 应用")
    linked = run(link, env)
    if linked.returncode:
        print(f"链接失败：\n{linked.stdout}", file=sys.stderr)
        return linked.returncode

    verify_macho(executable.read_bytes())

    app = build / "SMS3Dmap.app"
    if app.exists():
        shutil.rmtree(app)
    app.mkdir(parents=True)
    shutil.copy2(executable, app / "SMS3Dmap")
    shutil.copytree(PROJECT_ROOT / "Resources", app / MAP_DIR)

    icon_dir = PROJECT_ROOT / "iOS" / "Assets.xcassets" / "AppIcon.appiconset"
    icon_aliases = {
        "AppIcon-20@2x.png": "AppIcon-40.png",
        "AppIcon-20@3x.png": "AppIcon-60.png",
        "AppIcon-29@2x.png": "AppIcon-58.png",
        "AppIcon-29@3x.png": "AppIcon-87.png",
        "AppIcon-40@2x.png": "AppIcon-80.png",
        "AppIcon-40@3x.png": "AppIcon-120.png",
        "AppIcon-60@2x.png": "AppIcon-120.png",
        "AppIcon-60@3x.png": "AppIcon-180.png",
        "AppIcon-20.png": "AppIcon-20.png",
        "AppIcon-29.png": "AppIcon-29.png",
        "AppIcon-40.png": "AppIcon-40.png",
        "AppIcon-76.png": "AppIcon-76.png",
        "AppIcon-76@2x.png": "AppIcon-152.png",
        "AppIcon-83.5@2x.png": "AppIcon-167.png",
    }
    for alias, source in icon_aliases.items():
        shutil.copy2(icon_dir / source, app / alias)

    with (PROJECT_ROOT / "iOS" / "Info.plist").open("rb") as stream:
        plist = plistlib.load(stream)
    # Windows 不运行 Xcode 的 actool，使用实际打包的 PNG 文件声明图标。
    plist.pop("CFBundleIconName", None)
    plist["CFBundleSupportedPlatforms"] = ["iPhoneOS"]
    plist["UIDeviceFamily"] = [1, 2]
    for suffix, sizes in [("", ["20", "29", "40", "60"]), ("~ipad", ["20", "29", "40", "76", "83.5"])]:
        plist["CFBundleIcons" + suffix] = {
            "CFBundlePrimaryIcon": {"CFBundleIconFiles": ["AppIcon-" + s for s in sizes]}
        }
    (app / "Info.plist").write_bytes(plistlib.dumps(plist))

    ipa = build / ipa_name()
    with tempfile.TemporaryDirectory(dir=build) as stage:
        candidate = Path(stage) / ipa.name
        with zipfile.ZipFile(candidate, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            for path in sorted(app.rglob("*")):
                if path.is_file():
                    name = "Payload/" + app.name + "/" + path.relative_to(app).as_posix()
                    info = zipfile.ZipInfo.from_file(path, name)
                    info.create_system = 3  # Unix permissions, even when building on Windows
                    info.external_attr = (0o100755 if path == app / "SMS3Dmap" else 0o100644) << 16
                    archive.writestr(info, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
        print(verify_ipa(candidate))
        candidate.replace(ipa)

    print(f"构建完成：{app}")
    print(f"未签名 IPA：{ipa}")
    print("真机安装需签名，可将此 IPA 拖入 Sideloadly。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
