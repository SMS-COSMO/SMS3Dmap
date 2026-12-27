from __future__ import annotations

import hashlib
import plistlib
from pathlib import Path

from build_ios import ENGINE_C, ENGINE_CPP, FRAMEWORKS, FREETYPE_C, NATIVE_C, NATIVE_CPP
from verify_ipa import MAP_DIR

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "SMS3Dmap.xcodeproj" / "project.pbxproj"
BUILD_VERSION = plistlib.loads((ROOT / "iOS/Info.plist").read_bytes())["CFBundleVersion"]


def uid(key: str) -> str:
    return hashlib.md5(key.encode("utf-8")).hexdigest()[:24].upper()


def file_type(path: str) -> str:
    suffix = Path(path).suffix
    return {
        ".c": "sourcecode.c.c",
        ".m": "sourcecode.c.objc",
        ".cpp": "sourcecode.cpp.cpp",
        ".mm": "sourcecode.cpp.objcpp",
        ".h": "sourcecode.c.h",
        ".hpp": "sourcecode.cpp.h",
        ".plist": "text.plist.xml",
        ".xcassets": "wrapper.assetcatalog",
    }.get(suffix, "sourcecode.text")


lines: list[str] = []
file_references: dict[str, str] = {}
build_files: list[tuple[str, str, str]] = []


def add_file(path: str, file_kind: str | None = None) -> str:
    key = path.replace("\\", "/")
    if key not in file_references:
        file_references[key] = uid("file:" + key)
        kind = file_kind or file_type(key)
        relative = key
        for prefix in ("Vendor/freetype/", "Shared/", "iOS/"):
            if relative.startswith(prefix):
                relative = relative[len(prefix):]
                break
        lines.append(f"        {file_references[key]} /* {Path(key).name} */ = {{isa = PBXFileReference; lastKnownFileType = {kind}; name = {Path(key).name}; path = {relative}; sourceTree = \"<group>\"; }};")
    return file_references[key]


def add_source(path: str, flags: str = "") -> None:
    reference = add_file(path)
    build_id = uid("build:" + path)
    settings = f"; settings = {{COMPILER_FLAGS = \"{flags}\"}}" if flags else ""
    build_files.append((build_id, Path(path).name, "Sources"))
    lines.append(f"        {build_id} /* {Path(path).name} in Sources */ = {{isa = PBXBuildFile; fileRef = {reference} /* {Path(path).name} */{settings}; }};")


for relative in ENGINE_CPP + ENGINE_C + NATIVE_CPP + NATIVE_C:
    add_source(relative)
for relative in FREETYPE_C:
    add_source("Vendor/freetype/" + relative, "-DFT2_BUILD_LIBRARY -fvisibility=hidden")

header_files = [
    "Shared/renderAPI.h", "Shared/CampusLight.h", "Shared/world_data.h", "Shared/NAVIGATION.h", "Shared/MVP.h",
    "Shared/concurrency.h", "Shared/upgraded_list.h", "Shared/smol-atlas.h", "Shared/lz4.h",
    "Shared/stb_image.h", "Shared/bimap.hpp", "Shared/json.hpp", "Shared/solar_track.hpp",
    "Shared/SolTrack.h", "Shared/third_party/lzma/7zTypes.h", "Shared/third_party/lzma/LzmaDec.h",
    "Shared/third_party/lzma/Precomp.h", "Shared/third_party/lzma/lzma_codec.h",
    "iOS/AppDelegate.h", "iOS/GameViewController.h", "iOS/SMS3DBridge.h", "iOS/Info.plist",
]
for relative in header_files:
    add_file(relative)

# Preserve the source folder name, but never copy Resources itself to an iOS app.
map_phase = uid("phase:map-data")
map_build_files = []
for item in sorted((ROOT / "Resources").iterdir()):
    path = "Resources/" + item.name
    ref = add_file(path, "folder" if item.is_dir() else "text")
    bid = uid("build:" + path)
    lines.append(f"        {bid} /* {item.name} in {MAP_DIR} */ = {{isa = PBXBuildFile; fileRef = {ref}; }};")
    map_build_files.append(f"                {bid} /* {item.name} in {MAP_DIR} */,")
map_entries = "\n".join(map_build_files)
assets_id = uid("file:iOS/Assets.xcassets")
lines.append(f"        {assets_id} /* Assets.xcassets */ = {{isa = PBXFileReference; lastKnownFileType = wrapper.assetcatalog; path = Assets.xcassets; sourceTree = \"<group>\"; }};")
assets_build_id = uid("build:Assets.xcassets")
lines.append(f"        {assets_build_id} /* Assets.xcassets in Resources */ = {{isa = PBXBuildFile; fileRef = {assets_id}; }};")
product_id = uid("product:SMS3Dmap.app")
lines.append(f"        {product_id} /* SMS3Dmap.app */ = {{isa = PBXFileReference; explicitFileType = wrapper.application; includeInIndex = 0; path = SMS3Dmap.app; sourceTree = BUILT_PRODUCTS_DIR; }};")

main_group = uid("group:main")
products_group = uid("group:products")
ios_group = uid("group:iOS")
shared_group = uid("group:Shared")
vendor_group = uid("group:freetype")
target_id = uid("target:SMS3Dmap")
project_id = uid("project:SMS3Dmap")
project_config_id = uid("config-list:project")
target_config_id = uid("config-list:target")
sources_phase = uid("phase:sources")
frameworks_phase = uid("phase:frameworks")
resources_phase = uid("phase:resources")


def group_entries(prefix: str) -> str:
    result = []
    for path, reference in file_references.items():
        if path.startswith(prefix):
            result.append(f"                {reference} /* {Path(path).name} */,")
    return "\n".join(result)


source_build_entries = "\n".join(f"                {build_id} /* {name} in Sources */," for build_id, name, _ in build_files)
framework_flags = []
for framework in FRAMEWORKS:
    framework_flags += ["-framework", framework]
framework_flags += ["-liconv", "-lz"]
other_ldflags = ", ".join(f'"{flag}"' if flag.startswith("-") else flag for flag in framework_flags)


def config(name: str, debug: bool, target: bool) -> str:
    settings = [
        f"        {uid('config:' + name + (':target' if target else ':project'))} /* {name} */ = {{",
        "            isa = XCBuildConfiguration;",
        "            buildSettings = {",
        "                ALWAYS_SEARCH_USER_PATHS = NO;",
        "                CLANG_CXX_LANGUAGE_STANDARD = \"c++20\";",
        "                CLANG_CXX_LIBRARY = \"libc++\";",
        "                CLANG_ENABLE_OBJC_ARC = YES;",
        "                CLANG_WARN_NULLABILITY_COMPLETENESS = NO;",
        "                GCC_C_LANGUAGE_STANDARD = c11;",
        "                GCC_ENABLE_CPP_EXCEPTIONS = YES;",
        "                IPHONEOS_DEPLOYMENT_TARGET = 13.0;",
        "                SDKROOT = iphoneos;",
        "                SUPPORTED_PLATFORMS = \"iphoneos iphonesimulator\";",
        f"                GCC_OPTIMIZATION_LEVEL = {'0' if debug else '2'};",
        f"                GCC_GENERATE_DEBUGGING_SYMBOLS = {'YES' if debug else 'NO'};",
        f"                DEBUG_INFORMATION_FORMAT = {'dwarf' if debug else 'dwarf-with-dsym'};",
        f"                GCC_PREPROCESSOR_DEFINITIONS = (\"$(inherited)\", \"SMS_IOS=1\", \"LZ4_HEAPMODE=1\", \"GLES_SILENCE_DEPRECATION=1\"{', \"NDEBUG=1\"' if not debug else ''});",
        "                OTHER_CPLUSPLUSFLAGS = (\"-Wno-unqualified-std-cast-call\", \"-Wno-switch\");",
    ]
    if target:
        settings += [
            "                ASSETCATALOG_COMPILER_APPICON_NAME = AppIcon;",
            "                CODE_SIGN_STYLE = Automatic;",
            f"                CURRENT_PROJECT_VERSION = {BUILD_VERSION};",
            "                ENABLE_BITCODE = NO;",
            "                HEADER_SEARCH_PATHS = (\"$(SRCROOT)/Shared\", \"$(SRCROOT)/iOS\", \"$(SRCROOT)/Vendor/freetype/include\");",
            "                INFOPLIST_FILE = iOS/Info.plist;",
            "                LD_RUNPATH_SEARCH_PATHS = (\"$(inherited)\", \"@executable_path/Frameworks\");",
            f"                OTHER_LDFLAGS = ({other_ldflags});",
            "                PRODUCT_BUNDLE_IDENTIFIER = com.shenzhen.sms3dmap;",
            "                PRODUCT_NAME = SMS3Dmap;",
            "                TARGETED_DEVICE_FAMILY = \"1,2\";",
            "                VALIDATE_PRODUCT = YES;",
        ]
    settings += ["            };", f"            name = {name};", "        };"]
    return "\n".join(settings)


project_debug = uid("config:Debug:project")
project_release = uid("config:Release:project")
target_debug = uid("config:Debug:target")
target_release = uid("config:Release:target")

OUTPUT.parent.mkdir(parents=True, exist_ok=True)
with OUTPUT.open("w", encoding="utf-8", newline="\n") as output:
    output.write("// !$*UTF8*$!\n")
    output.write("{\n    archiveVersion = 1;\n    classes = {};\n    objectVersion = 54;\n    objects = {\n")
    output.write("\n".join(lines) + "\n")
    output.write(f"""
        {main_group} = {{
            isa = PBXGroup;
            children = (
                {ios_group} /* iOS */,
                {shared_group} /* Shared */,
                {vendor_group} /* freetype */,
{group_entries('Resources/')}
                {products_group} /* Products */,
            );
            sourceTree = "<group>";
        }};
        {products_group} = {{ isa = PBXGroup; children = ({product_id} /* SMS3Dmap.app */); name = Products; sourceTree = "<group>"; }};
        {ios_group} = {{
            isa = PBXGroup;
            children = (
{group_entries('iOS/')}
                {assets_id} /* Assets.xcassets */,
            );
            path = iOS;
            sourceTree = "<group>";
        }};
        {shared_group} = {{
            isa = PBXGroup;
            children = (
{group_entries('Shared/')}
            );
            path = Shared;
            sourceTree = "<group>";
        }};
        {vendor_group} = {{
            isa = PBXGroup;
            children = (
{group_entries('Vendor/freetype/')}
            );
            path = Vendor/freetype;
            sourceTree = "<group>";
        }};
        {sources_phase} = {{
            isa = PBXSourcesBuildPhase;
            buildActionMask = 2147483647;
            files = (
{source_build_entries}
            );
            runOnlyForDeploymentPostprocessing = 0;
        }};
        {frameworks_phase} = {{ isa = PBXFrameworksBuildPhase; buildActionMask = 2147483647; files = (); runOnlyForDeploymentPostprocessing = 0; }};
        {resources_phase} = {{
            isa = PBXResourcesBuildPhase;
            buildActionMask = 2147483647;
            files = (
                {assets_build_id} /* Assets.xcassets in Resources */,
            );
            runOnlyForDeploymentPostprocessing = 0;
        }};
        {map_phase} = {{
            isa = PBXCopyFilesBuildPhase;
            buildActionMask = 2147483647;
            dstPath = {MAP_DIR};
            dstSubfolderSpec = 7;
            files = (
{map_entries}
            );
            name = "Copy {MAP_DIR}";
            runOnlyForDeploymentPostprocessing = 0;
        }};
        {target_id} = {{
            isa = PBXNativeTarget;
            buildConfigurationList = {target_config_id};
            buildPhases = ({sources_phase}, {frameworks_phase}, {resources_phase}, {map_phase});
            buildRules = ();
            dependencies = ();
            name = SMS3Dmap;
            productName = SMS3Dmap;
            productReference = {product_id};
            productType = "com.apple.product-type.application";
        }};
        {project_id} = {{
            isa = PBXProject;
            attributes = {{ LastUpgradeCheck = 1500; TargetAttributes = {{ {target_id} = {{ CreatedOnToolsVersion = 15.0; }}; }}; }};
            buildConfigurationList = {project_config_id};
            compatibilityVersion = "Xcode 12.0";
            developmentRegion = en;
            hasScannedForEncodings = 0;
            knownRegions = (en, Base, zh_CN);
            mainGroup = {main_group};
            productRefGroup = {products_group};
            projectDirPath = "";
            projectRoot = "";
            targets = ({target_id});
        }};
        {project_config_id} = {{
            isa = XCConfigurationList;
            buildConfigurations = ({project_debug} /* Debug */, {project_release} /* Release */);
            defaultConfigurationIsVisible = 0;
            defaultConfigurationName = Release;
        }};
        {target_config_id} = {{
            isa = XCConfigurationList;
            buildConfigurations = ({target_debug} /* Debug */, {target_release} /* Release */);
            defaultConfigurationIsVisible = 0;
            defaultConfigurationName = Release;
        }};
""")
    output.write(config("Debug", True, False) + "\n")
    output.write(config("Release", False, False) + "\n")
    output.write(config("Debug", True, True) + "\n")
    output.write(config("Release", False, True) + "\n")
    output.write("    };\n    rootObject = " + project_id + ";\n}\n")

scheme_path = ROOT / "SMS3Dmap.xcodeproj" / "xcshareddata" / "xcschemes" / "SMS3Dmap.xcscheme"
scheme_path.parent.mkdir(parents=True, exist_ok=True)
scheme_path.write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<Scheme LastUpgradeVersion="1500" version="1.7">
    <BuildAction parallelizeBuildables="YES" buildImplicitDependencies="YES">
        <BuildActionEntries>
            <BuildActionEntry buildForTesting="YES" buildForRunning="YES" buildForProfiling="YES" buildForArchiving="YES" buildForAnalyzing="YES">
                <BuildableReference BuildableIdentifier="primary" BlueprintIdentifier="{target_id}" BuildableName="SMS3Dmap.app" BlueprintName="SMS3Dmap" ReferencedContainer="container:SMS3Dmap.xcodeproj" />
            </BuildActionEntry>
        </BuildActionEntries>
    </BuildAction>
    <TestAction buildConfiguration="Debug" selectedDebuggerIdentifier="Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier="Xcode.DebuggerFoundation.Launcher.LLDB" shouldUseLaunchSchemeArgsEnv="YES" />
    <LaunchAction buildConfiguration="Debug" selectedDebuggerIdentifier="Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier="Xcode.DebuggerFoundation.Launcher.LLDB" launchStyle="0" useCustomWorkingDirectory="NO" ignoresPersistentStateOnLaunch="NO" debugDocumentVersioning="YES" debugServiceExtension="internal" allowLocationSimulation="YES">
        <BuildableProductRunnable runnableDebuggingMode="0">
            <BuildableReference BuildableIdentifier="primary" BlueprintIdentifier="{target_id}" BuildableName="SMS3Dmap.app" BlueprintName="SMS3Dmap" ReferencedContainer="container:SMS3Dmap.xcodeproj" />
        </BuildableProductRunnable>
    </LaunchAction>
    <ProfileAction buildConfiguration="Release" shouldUseLaunchSchemeArgsEnv="YES" savedToolIdentifier="" useCustomWorkingDirectory="NO" debugDocumentVersioning="YES">
        <BuildableProductRunnable runnableDebuggingMode="0">
            <BuildableReference BuildableIdentifier="primary" BlueprintIdentifier="{target_id}" BuildableName="SMS3Dmap.app" BlueprintName="SMS3Dmap" ReferencedContainer="container:SMS3Dmap.xcodeproj" />
        </BuildableProductRunnable>
    </ProfileAction>
    <AnalyzeAction buildConfiguration="Debug" />
    <ArchiveAction buildConfiguration="Release" revealArchiveInOrganizer="YES" />
</Scheme>
''', encoding="utf-8", newline="\n")

print(f"已生成 {OUTPUT} 与共享 Scheme")
