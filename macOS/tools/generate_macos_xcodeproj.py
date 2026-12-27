from __future__ import annotations

import hashlib
import plistlib
from pathlib import Path

from sources import ENGINE_C, ENGINE_CPP, FREETYPE_C

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "SMS3Dmap-macOS.xcodeproj" / "project.pbxproj"
BUILD_VERSION = plistlib.loads((ROOT / "macOS/Info.plist").read_bytes())["CFBundleVersion"]
NATIVE_CPP = ["macOS/MacAppDelegate.mm", "macOS/MacOpenGLView.mm", "macOS/PlatformBridge.mm"]
NATIVE_C = ["macOS/main.m"]


def uid(key: str) -> str:
    return hashlib.md5(key.encode("utf-8")).hexdigest()[:24].upper()


def file_type(path: str) -> str:
    return {
        ".c": "sourcecode.c.c", ".m": "sourcecode.c.objc",
        ".cpp": "sourcecode.cpp.cpp", ".mm": "sourcecode.cpp.objcpp",
        ".h": "sourcecode.c.h", ".hpp": "sourcecode.cpp.h", ".plist": "text.plist.xml",
    }.get(Path(path).suffix, "sourcecode.text")


lines: list[str] = []
file_references: dict[str, str] = {}
build_files: list[tuple[str, str]] = []


def relative_path(path: str) -> str:
    for prefix in ("Vendor/freetype/", "Shared/", "macOS/"):
        if path.startswith(prefix):
            return path[len(prefix):]
    return path


def add_file(path: str) -> str:
    if path not in file_references:
        reference = uid("mac-file:" + path)
        file_references[path] = reference
        lines.append(f"        {reference} /* {Path(path).name} */ = {{isa = PBXFileReference; lastKnownFileType = {file_type(path)}; name = {Path(path).name}; path = {relative_path(path)}; sourceTree = \"<group>\"; }};")
    return file_references[path]


def add_source(path: str, flags: str = "") -> None:
    reference = add_file(path)
    build = uid("mac-build:" + path)
    settings = f"; settings = {{COMPILER_FLAGS = \"{flags}\"}}" if flags else ""
    lines.append(f"        {build} /* {Path(path).name} in Sources */ = {{isa = PBXBuildFile; fileRef = {reference} /* {Path(path).name} */{settings}; }};")
    build_files.append((build, Path(path).name))


for source in ENGINE_CPP + ENGINE_C + NATIVE_CPP + NATIVE_C:
    add_source(source)
for source in FREETYPE_C:
    add_source("Vendor/freetype/" + source, "-DFT2_BUILD_LIBRARY -fvisibility=hidden")
for header in (
    "Shared/renderAPI.h", "Shared/world_data.h", "Shared/NAVIGATION.h", "Shared/MVP.h",
    "Shared/concurrency.h", "Shared/upgraded_list.h", "Shared/smol-atlas.h", "Shared/lz4.h",
    "Shared/stb_image.h", "Shared/bimap.hpp", "Shared/json.hpp", "Shared/solar_track.hpp",
    "Shared/SolTrack.h", "Shared/third_party/lzma/7zTypes.h", "Shared/third_party/lzma/LzmaDec.h",
    "Shared/third_party/lzma/Precomp.h", "Shared/third_party/lzma/lzma_codec.h",
    "macOS/MacAppDelegate.h", "macOS/MacOpenGLView.h", "macOS/MacBridge.h", "macOS/Info.plist",
    "macOS/SMS3DBridge.h",
):
    add_file(header)

resources = uid("mac-file:Resources")
resources_build = uid("mac-build:Resources")
assets = uid("mac-file:Assets")
assets_build = uid("mac-build:Assets")
product = uid("mac-product")
lines += [
    f"        {resources} /* Resources */ = {{isa = PBXFileReference; lastKnownFileType = folder; path = Resources; sourceTree = \"<group>\"; }};",
    f"        {resources_build} /* Resources in Resources */ = {{isa = PBXBuildFile; fileRef = {resources}; }};",
    f"        {assets} /* Assets.xcassets */ = {{isa = PBXFileReference; lastKnownFileType = wrapper.assetcatalog; path = Assets.xcassets; sourceTree = \"<group>\"; }};",
    f"        {assets_build} /* Assets.xcassets in Resources */ = {{isa = PBXBuildFile; fileRef = {assets}; }};",
    f"        {product} /* SMS3Dmap-macOS.app */ = {{isa = PBXFileReference; explicitFileType = wrapper.application; includeInIndex = 0; path = \"SMS3Dmap-macOS.app\"; sourceTree = BUILT_PRODUCTS_DIR; }};",
]

main_group = uid("mac-group:main")
products_group = uid("mac-group:products")
native_group = uid("mac-group:native")
shared_group = uid("mac-group:shared")
vendor_group = uid("mac-group:vendor")
project = uid("mac-project")
target = uid("mac-target")
project_configs = uid("mac-config-list:project")
target_configs = uid("mac-config-list:target")
sources_phase = uid("mac-phase:sources")
frameworks_phase = uid("mac-phase:frameworks")
resources_phase = uid("mac-phase:resources")


def group_entries(prefix: str) -> str:
    return "\n".join(f"                {ref} /* {Path(path).name} */," for path, ref in file_references.items() if path.startswith(prefix))


source_entries = "\n".join(f"                {build} /* {name} in Sources */," for build, name in build_files)


def configuration(name: str, debug: bool, target_config: bool) -> str:
    key = f"mac-config:{name}:{'target' if target_config else 'project'}"
    definitions = f"(\"$(inherited)\", \"SMS_MACOS=1\", \"GL_SILENCE_DEPRECATION=1\"{', \"NDEBUG=1\"' if not debug else ''})"
    settings = [
        f"        {uid(key)} /* {name} */ = {{",
        "            isa = XCBuildConfiguration;",
        "            buildSettings = {",
        "                ALWAYS_SEARCH_USER_PATHS = NO;",
        "                CLANG_CXX_LANGUAGE_STANDARD = \"c++20\";",
        "                CLANG_CXX_LIBRARY = \"libc++\";",
        "                CLANG_ENABLE_OBJC_ARC = YES;",
        "                CLANG_WARN_NULLABILITY_COMPLETENESS = NO;",
        "                GCC_C_LANGUAGE_STANDARD = c11;",
        "                GCC_ENABLE_CPP_EXCEPTIONS = YES;",
        "                SDKROOT = macosx;",
        "                SUPPORTED_PLATFORMS = macosx;",
        "                MACOSX_DEPLOYMENT_TARGET = 12.0;",
        f"                GCC_OPTIMIZATION_LEVEL = {'0' if debug else '2'};",
        f"                GCC_GENERATE_DEBUGGING_SYMBOLS = {'YES' if debug else 'NO'};",
        f"                DEBUG_INFORMATION_FORMAT = {'dwarf' if debug else 'dwarf-with-dsym'};",
        "                OTHER_CPLUSPLUSFLAGS = (\"-Wno-unqualified-std-cast-call\", \"-Wno-switch\");",
    ]
    if target_config:
        settings += [
            "                ASSETCATALOG_COMPILER_APPICON_NAME = AppIcon;",
            "                CODE_SIGN_ENTITLEMENTS = macOS/SMS3Dmap.entitlements;",
            "                CODE_SIGN_STYLE = Automatic;",
            f"                CURRENT_PROJECT_VERSION = {BUILD_VERSION};",
            "                ENABLE_BITCODE = NO;",
            "                ENABLE_HARDENED_RUNTIME = YES;",
            f"                GCC_PREPROCESSOR_DEFINITIONS = {definitions};",
            "                HEADER_SEARCH_PATHS = (\"$(SRCROOT)/Shared\", \"$(SRCROOT)/macOS\", \"$(SRCROOT)/Vendor/freetype/include\");",
            "                INFOPLIST_FILE = macOS/Info.plist;",
            "                LD_RUNPATH_SEARCH_PATHS = (\"$(inherited)\", \"@executable_path/../Frameworks\");",
            "                OTHER_LDFLAGS = (\"-framework\", Cocoa, \"-framework\", OpenGL, \"-framework\", CoreLocation, \"-framework\", CoreFoundation, \"-liconv\", \"-lz\");",
            "                PRODUCT_BUNDLE_IDENTIFIER = com.shenzhen.sms3dmap.macos;",
            "                PRODUCT_NAME = \"SMS3Dmap-macOS\";",
            "                VALIDATE_PRODUCT = YES;",
        ]
    settings += ["            };", f"            name = {name};", "        };"]
    return "\n".join(settings)


OUTPUT.parent.mkdir(parents=True, exist_ok=True)
with OUTPUT.open("w", encoding="utf-8", newline="\n") as out:
    out.write("// !$*UTF8*$!\n{\n    archiveVersion = 1;\n    classes = {};\n    objectVersion = 54;\n    objects = {\n")
    out.write("\n".join(lines) + "\n")
    out.write(f"""
        {main_group} = {{ isa = PBXGroup; children = ({native_group}, {shared_group}, {vendor_group}, {resources}, {products_group}); sourceTree = "<group>"; }};
        {products_group} = {{ isa = PBXGroup; children = ({product}); name = Products; sourceTree = "<group>"; }};
        {native_group} = {{ isa = PBXGroup; children = (
{group_entries('macOS/')}
                {assets},
        ); path = macOS; sourceTree = "<group>"; }};
        {shared_group} = {{ isa = PBXGroup; children = (
{group_entries('Shared/')}
        ); path = Shared; sourceTree = "<group>"; }};
        {vendor_group} = {{ isa = PBXGroup; children = (
{group_entries('Vendor/freetype/')}
        ); path = Vendor/freetype; sourceTree = "<group>"; }};
        {sources_phase} = {{ isa = PBXSourcesBuildPhase; buildActionMask = 2147483647; files = (
{source_entries}
        ); runOnlyForDeploymentPostprocessing = 0; }};
        {frameworks_phase} = {{ isa = PBXFrameworksBuildPhase; buildActionMask = 2147483647; files = (); runOnlyForDeploymentPostprocessing = 0; }};
        {resources_phase} = {{ isa = PBXResourcesBuildPhase; buildActionMask = 2147483647; files = ({resources_build}, {assets_build}); runOnlyForDeploymentPostprocessing = 0; }};
        {target} = {{
            isa = PBXNativeTarget;
            buildConfigurationList = {target_configs};
            buildPhases = ({sources_phase}, {frameworks_phase}, {resources_phase});
            buildRules = (); dependencies = (); name = "SMS3Dmap-macOS"; productName = "SMS3Dmap-macOS";
            productReference = {product}; productType = "com.apple.product-type.application";
        }};
        {project} = {{
            isa = PBXProject; attributes = {{ LastUpgradeCheck = 1500; TargetAttributes = {{ {target} = {{ CreatedOnToolsVersion = 15.0; }}; }}; }};
            buildConfigurationList = {project_configs}; compatibilityVersion = "Xcode 12.0"; developmentRegion = en;
            hasScannedForEncodings = 0; knownRegions = (en, Base, zh_CN); mainGroup = {main_group}; productRefGroup = {products_group};
            projectDirPath = ""; projectRoot = ""; targets = ({target});
        }};
        {project_configs} = {{ isa = XCConfigurationList; buildConfigurations = ({uid('mac-config:Debug:project')}, {uid('mac-config:Release:project')}); defaultConfigurationIsVisible = 0; defaultConfigurationName = Release; }};
        {target_configs} = {{ isa = XCConfigurationList; buildConfigurations = ({uid('mac-config:Debug:target')}, {uid('mac-config:Release:target')}); defaultConfigurationIsVisible = 0; defaultConfigurationName = Release; }};
""")
    for target_config in (False, True):
        out.write(configuration("Debug", True, target_config) + "\n")
        out.write(configuration("Release", False, target_config) + "\n")
    out.write(f"    }};\n    rootObject = {project};\n}}\n")

scheme = ROOT / "SMS3Dmap-macOS.xcodeproj" / "xcshareddata" / "xcschemes" / "SMS3Dmap-macOS.xcscheme"
scheme.parent.mkdir(parents=True, exist_ok=True)
reference = f'BuildableIdentifier="primary" BlueprintIdentifier="{target}" BuildableName="SMS3Dmap-macOS.app" BlueprintName="SMS3Dmap-macOS" ReferencedContainer="container:SMS3Dmap-macOS.xcodeproj"'
scheme.write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<Scheme LastUpgradeVersion="1500" version="1.7">
    <BuildAction parallelizeBuildables="YES" buildImplicitDependencies="YES"><BuildActionEntries><BuildActionEntry buildForTesting="YES" buildForRunning="YES" buildForProfiling="YES" buildForArchiving="YES" buildForAnalyzing="YES"><BuildableReference {reference} /></BuildActionEntry></BuildActionEntries></BuildAction>
    <TestAction buildConfiguration="Debug" selectedDebuggerIdentifier="Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier="Xcode.DebuggerFoundation.Launcher.LLDB" shouldUseLaunchSchemeArgsEnv="YES" />
    <LaunchAction buildConfiguration="Debug" selectedDebuggerIdentifier="Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier="Xcode.DebuggerFoundation.Launcher.LLDB" launchStyle="0" useCustomWorkingDirectory="NO" ignoresPersistentStateOnLaunch="NO" debugDocumentVersioning="YES" debugServiceExtension="internal" allowLocationSimulation="YES"><BuildableProductRunnable runnableDebuggingMode="0"><BuildableReference {reference} /></BuildableProductRunnable></LaunchAction>
    <ProfileAction buildConfiguration="Release" shouldUseLaunchSchemeArgsEnv="YES" savedToolIdentifier="" useCustomWorkingDirectory="NO" debugDocumentVersioning="YES"><BuildableProductRunnable runnableDebuggingMode="0"><BuildableReference {reference} /></BuildableProductRunnable></ProfileAction>
    <AnalyzeAction buildConfiguration="Debug" /><ArchiveAction buildConfiguration="Release" revealArchiveInOrganizer="YES" />
</Scheme>
''', encoding="utf-8", newline="\n")
print(f"已生成 {OUTPUT} 与共享 Scheme")
