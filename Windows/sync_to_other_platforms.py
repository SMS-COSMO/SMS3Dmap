#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""SMS3Dmap：把 Windows 真源里的共享源码与官方资源同步到 Web / Android / WeChat / iOS / macOS。

放在 Windows 工程目录（C:\project\Visual_Studio\深中3D导航地图）下运行：

    python sync_to_other_platforms.py              # 同步全部（源码 + 资源）
    python sync_to_other_platforms.py --dry-run    # 只预览源码差异，不写任何文件
    python sync_to_other_platforms.py --platform web android
    python sync_to_other_platforms.py --skip-assets
    python sync_to_other_platforms.py --skip-sources

约定（2026-12-24）：
  * 共享 C++ 只改 Windows 真源，本脚本负责生成其他平台的 UTF-8 副本；不要直接改平台的共享副本。
  * 共享源码清单内的文件才会被复制：只包含跨平台共享的我们自己写的代码及必须一起维护的第三方头/源；
    AndroidJNIHelper.h、AndroidOut.*、test.h、resource.h、工具程序等平台私有文件不在清单内。
  * 源码读取：UTF-8 优先，否则按 GB18030 解码后写成无 BOM 的 UTF-8（保留源文件 CRLF）。
    如果目标文件除换行/BOM 外文本一致，则视为未变化，不重写。
  * 资源：shaders/、textures/、region/、freetype/simhei.ttf、location.txt、
    location_anchors.json、preload_chars.txt。永远不同步 player_data.json / 日志 / 构建产物。
  * Web 资源复用 tools/sync_windows_assets.py（含字体子集）；微信复用 native/sync_assets.py +
    native/pack_subpackages.py（含 .png 别名与分包）；Android 由本脚本直接镜像到 app/src/main/assets。
  * iOS / macOS 不套用 SHARED_SOURCES（它们共享源码里带 Apple 平台补丁）：分别调用
    各自的 tools/sync_from_windows.py（同步源码+资源后应用 ios-engine.patch）；
    因此这两个平台不受 --skip-sources / --skip-assets 影响。
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent          # C:\project\Visual_Studio\深中3D导航地图
PROJECT_ROOT = BASE_DIR.parent.parent               # C:\project
WIN_SMS = BASE_DIR / 'SMS3Dmap'
WIN_INCLUDE = BASE_DIR / 'include'

WEB_ROOT = PROJECT_ROOT / 'web' / 'SMS3Dmap'
ANDROID_ROOT = PROJECT_ROOT / 'Android_Studio' / 'SMS3Dmap'
ANDROID_MAIN = ANDROID_ROOT / 'app' / 'src' / 'main'
WECHAT_ROOT = PROJECT_ROOT / 'WeChatProjects' / 'SMS3Dmap'
IOS_ROOT = PROJECT_ROOT / 'ios' / 'SMS3Dmap'
MACOS_ROOT = PROJECT_ROOT / 'macOS' / 'SMS3Dmap'

# 直接按 SHARED_SOURCES 镜像的三端；iOS/macOS 走各自带 Apple 补丁的同步脚本。
ALL = ('web', 'android', 'wechat')
DELEGATED = ('ios', 'macos')
ALL_PLATFORMS = ALL + DELEGATED

# (相对 Windows 工程根的源路径, 接收该文件的平台)
# 说明：solar_track.*、smol-atlas.*、lz4.*、stb_image.h、SolTrack.*、bimap.hpp、json.hpp、
# third_party/lzma/* 是随源码一起维护的第三方依赖，改动时也需要同步到各端（保持一致）。
SHARED_SOURCES = (
    # 第一方跨平台核心
    ('SMS3Dmap/SMS3Dmap.cpp', ALL),
    ('SMS3Dmap/renderAPI.h', ALL),
    ('SMS3Dmap/world_data.h', ALL),
    ('SMS3Dmap/NAVIGATION.h', ALL),
    ('SMS3Dmap/MVP.h', ALL),
    ('SMS3Dmap/concurrency.h', ALL),
    ('SMS3Dmap/upgraded_list.h', ALL),
    ('SMS3Dmap/随机字符串.h', ('android', 'wechat')),
    ('include/solar_track.cpp', ALL),
    ('include/solar_track.hpp', ALL),
    ('SMS3Dmap/third_party/lzma/lzma_codec.h', ALL),
    # 共享的第三方依赖（版本保持一致；一般不用改）
    ('SMS3Dmap/smol-atlas.cpp', ALL),
    ('SMS3Dmap/smol-atlas.h', ALL),
    ('SMS3Dmap/lz4.c', ALL),
    ('SMS3Dmap/lz4.h', ALL),
    ('SMS3Dmap/stb_image.h', ALL),
    ('include/SolTrack.c', ALL),
    ('include/SolTrack.h', ALL),
    ('include/bimap.hpp', ALL),
    ('include/json.hpp', ALL),
    ('SMS3Dmap/third_party/lzma/7zTypes.h', ALL),
    ('SMS3Dmap/third_party/lzma/LzmaDec.c', ALL),
    ('SMS3Dmap/third_party/lzma/LzmaDec.h', ALL),
    ('SMS3Dmap/third_party/lzma/Precomp.h', ALL),
    # 仅微信端需要、与 Windows 端共用的兼容层/辅助头
    ('SMS3Dmap/IME_inputer.h', ('wechat',)),
    ('SMS3Dmap/Windows.h', ('wechat',)),
    ('include/identifier_check.hpp', ('wechat',)),
)

# Android 的 SolTrack.c 历史上为了用引号相对包含做了平台适配；从 Windows 同步时自动还原这一行。
ANDROID_SOLTRACK = 'include/SolTrack.c'

ASSET_MIRROR_DIRS = ('shaders', 'textures', 'region')
ASSET_SINGLE_FILES = (
    'location.txt',
    'location_anchors.json',
    'preload_chars.txt',
    'freetype/simhei.ttf',
)


def norm_text(s: str) -> str:
    return s.replace('\r\n', '\n').replace('\ufeff', '')


def decode_source_bytes(raw: bytes) -> str:
    """与仓库里原有同步脚本一致的解码顺序：UTF-8（去 BOM）优先，否则 GB18030。"""
    if raw.startswith(b'\xef\xbb\xbf'):
        raw = raw[3:]
    try:
        return raw.decode('utf-8')
    except UnicodeDecodeError:
        return raw.decode('gb18030')


def platform_source_root(platform: str) -> Path:
    if platform == 'web':
        return WEB_ROOT / 'src'
    if platform == 'android':
        return ANDROID_MAIN / 'cpp'
    if platform == 'wechat':
        return WECHAT_ROOT / 'native' / 'src'
    raise ValueError(platform)


def destination_relative(platform: str, src_rel: str) -> str:
    """把相对 Windows 工程根的路径映射到各平台源码根下的相对路径。"""
    if platform == 'wechat':
        # 微信 native/src 保留 include/ 与 third_party/ 子目录
        return src_rel[len('SMS3Dmap/'):] if src_rel.startswith('SMS3Dmap/') else src_rel
    # Web 的 src/ 与 Android 的 cpp/ 都采用扁平布局：include 下的头直接放根，third_party 保持子目录
    if src_rel.startswith('SMS3Dmap/'):
        return src_rel[len('SMS3Dmap/'):]
    if src_rel.startswith('include/'):
        return src_rel[len('include/'):]
    return src_rel


def expected_source_text(platform: str, src_rel: str) -> str:
    text = decode_source_bytes((BASE_DIR / src_rel).read_bytes())
    if platform == 'android' and src_rel == ANDROID_SOLTRACK:
        text = text.replace('#include <SolTrack.h>', '#include "SolTrack.h"')
    return text



def delegated_root(platform: str) -> Path:
    if platform == 'ios':
        return IOS_ROOT
    if platform == 'macos':
        return MACOS_ROOT
    raise ValueError(platform)


def sync_delegated(platform: str, dry_run: bool) -> None:
    """iOS/macOS：调用工程自带的 sync_from_windows.py（含资源与 Apple 补丁）。"""
    root = delegated_root(platform)
    script = root / 'tools' / 'sync_from_windows.py'
    if not script.is_file():
        raise SystemExit(f'[错误] 缺少 {platform} 专用同步脚本: {script}')
    cmd = [sys.executable, str(script), '--source', str(BASE_DIR)]
    if dry_run:
        env = os.environ.copy()
        env['PYTHONIOENCODING'] = 'utf-8'
        env['PYTHONUTF8'] = '1'
        res = subprocess.run(cmd + ['--dry-run'], cwd=str(root), env=env, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace')
        if res.returncode:
            print(res.stdout)
            raise SystemExit(f'[错误] {platform} 专用脚本 --dry-run 失败（exit {res.returncode}）')
        copied = sum(1 for ln in res.stdout.splitlines() if ' -> ' in ln)
        print(f'[{platform}] dry-run：将复制 {copied} 个源/资源文件（sync_from_windows.py；未写文件）')
        return
    run_platform_script(cmd, cwd=root)


def sync_sources(platform: str, dry_run: bool) -> tuple[int, int, int, list[str]]:
    """返回 (unchanged, updated, added, change_lines)。"""
    src_root = platform_source_root(platform)
    if not src_root.is_dir():
        raise SystemExit(f'[错误] 平台源码目录不存在: {src_root}')
    unchanged = updated = added = 0
    lines: list[str] = []
    for src_rel, targets in SHARED_SOURCES:
        if platform not in targets:
            continue
        src = BASE_DIR / src_rel
        if not src.is_file():
            raise SystemExit(f'[错误] 共享源文件缺失: {src}')
        dst = src_root.joinpath(*destination_relative(platform, src_rel).split('/'))
        text = expected_source_text(platform, src_rel)
        new_bytes = text.encode('utf-8')
        if dst.is_file():
            old = decode_source_bytes(dst.read_bytes())
            if norm_text(old) == norm_text(text):
                unchanged += 1
                continue
            if dry_run:
                lines.append('  M ' + destination_relative(platform, src_rel))
                updated += 1
                continue
            dst.write_bytes(new_bytes)
            lines.append('  M ' + destination_relative(platform, src_rel))
            updated += 1
        else:
            if dry_run:
                lines.append('  A ' + destination_relative(platform, src_rel))
                added += 1
                continue
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(new_bytes)
            lines.append('  A ' + destination_relative(platform, src_rel))
            added += 1
    return unchanged, updated, added, lines


def copy_if_changed(src: Path, dst: Path) -> str:
    data = src.read_bytes()
    if dst.is_file() and dst.read_bytes() == data:
        return 'unchanged'
    existed = dst.is_file()
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    return 'updated' if existed else 'added'


def mirror_dir(src_dir: Path, dst_dir: Path) -> dict:
    """把 src_dir 镜像到 dst_dir：更新/新增/删除 dst 中多余的旧文件。"""
    result = {'added': 0, 'updated': 0, 'deleted': 0, 'unchanged': 0}
    src_files = {p.relative_to(src_dir).as_posix(): p for p in src_dir.rglob('*') if p.is_file()}
    dst_files = {p.relative_to(dst_dir).as_posix(): p for p in dst_dir.rglob('*') if p.is_file()} if dst_dir.is_dir() else {}
    for rel, sp in sorted(src_files.items()):
        dp = dst_dir.joinpath(*rel.split('/'))
        st = copy_if_changed(sp, dp)
        result[st] += 1
    for rel in sorted(set(dst_files) - set(src_files)):
        (dst_dir.joinpath(*rel.split('/'))).unlink()
        result['deleted'] += 1
    return result


def sync_android_assets() -> None:
    """Android assets 采用直接镜像（保持 assets 原名、不做 .png 改名）。"""
    assets = ANDROID_MAIN / 'assets'
    if not assets.is_dir():
        raise SystemExit(f'[错误] Android assets 目录不存在: {assets}')
    totals = {'added': 0, 'updated': 0, 'deleted': 0, 'unchanged': 0}
    for rel in ASSET_SINGLE_FILES:
        sp = WIN_SMS.joinpath(*rel.split('/'))
        dp = assets.joinpath(*rel.split('/'))
        if not sp.is_file():
            raise SystemExit(f'[错误] Windows 资源文件缺失: {sp}')
        st = copy_if_changed(sp, dp)
        totals[st] += 1
        if st != 'unchanged':
            print(f'  {st:9s} assets/{rel}')
    for d in ASSET_MIRROR_DIRS:
        sp = WIN_SMS / d
        if not sp.is_dir():
            raise SystemExit(f'[错误] Windows 资源目录缺失: {sp}')
        r = mirror_dir(sp, assets / d)
        for k in totals:
            totals[k] += r[k]
        print(f'  {d:8s}: +{r["added"]} ~{r["updated"]} -{r["deleted"]} (= {r["unchanged"]})')
    if not any(totals[k] for k in ('added', 'updated', 'deleted')):
        print('  Android 资源：无变化')


def run_platform_script(cmd: list[str], cwd: Path | None = None) -> None:
    print('$ ' + ' '.join(str(x) for x in cmd), flush=True)
    env = os.environ.copy()
    env['PYTHONIOENCODING'] = 'utf-8'
    env['PYTHONUTF8'] = '1'
    result = subprocess.run([str(x) for x in cmd], cwd=str(cwd) if cwd else None, env=env)
    if result.returncode != 0:
        raise SystemExit(f'[错误] 子脚本失败（exit {result.returncode}）: {" ".join(str(x) for x in cmd)}')


def sync_web_assets() -> None:
    print('\n[web] 资源：调用 tools/sync_windows_assets.py（region/shaders/textures + 数据表 + 字体子集）')
    run_platform_script([sys.executable, str(WEB_ROOT / 'tools' / 'sync_windows_assets.py')], cwd=WEB_ROOT)


def sync_wechat_assets() -> None:
    print('\n[wechat] 资源：native/sync_assets.py + native/pack_subpackages.py（.png 别名 + 分包 + assets.js）')
    run_platform_script([sys.executable, str(WECHAT_ROOT / 'native' / 'sync_assets.py')], cwd=WECHAT_ROOT)
    run_platform_script([sys.executable, str(WECHAT_ROOT / 'native' / 'pack_subpackages.py')], cwd=WECHAT_ROOT)


def main() -> int:
    try:
        sys.stdout.reconfigure(encoding='utf-8', errors='replace', line_buffering=True)
        sys.stderr.reconfigure(encoding='utf-8', errors='replace', line_buffering=True)
    except Exception:
        pass

    parser = argparse.ArgumentParser(description='把 Windows 真源的共享源码 UTF-8 副本与官方资源同步到 Web / Android / WeChat / iOS / macOS。')
    parser.add_argument('--dry-run', action='store_true', help='只预览共享源码差异（iOS/macOS 预览不写文件）')
    parser.add_argument('--platform', nargs='+', choices=ALL_PLATFORMS, default=list(ALL_PLATFORMS), help='只同步指定平台（默认全部）')
    parser.add_argument('--skip-sources', action='store_true', help='跳过 Web/Android/WeChat 共享源码（iOS/macOS 不受影响）')
    parser.add_argument('--skip-assets', action='store_true', help='跳过 Web/Android/WeChat 资源（iOS/macOS 不受影响）')
    args = parser.parse_args()
    platforms = [p for p in ALL_PLATFORMS if p in args.platform]
    direct = [p for p in platforms if p in ALL]
    delegated = [p for p in platforms if p in DELEGATED]

    print('Windows 真源 :', BASE_DIR)
    for p in direct:
        print(f'  -> {p:7s}: {platform_source_root(p).parent if p != "android" else ANDROID_MAIN}')
    for p in delegated:
        print(f'  -> {p:7s}: {delegated_root(p)}（专用 sync_from_windows.py；含 Apple 补丁）')

    if not args.skip_sources and direct:
        print('\n===== 共享源码（UTF-8 副本，Web / Android / WeChat）=====')
        for p in direct:
            unchanged, updated, added, lines = sync_sources(p, args.dry_run)
            print(f'[{p}] 源码：{len(lines)} 个差异；未变 {unchanged}' + (f'，修改 {updated}，新增 {added}' if lines else ''))
            for l in lines:
                print(l)
            if not lines:
                print('  无变化')

    if delegated:
        if args.skip_sources or args.skip_assets:
            print('\n[说明] iOS/macOS 由各自 sync_from_windows.py 一次处理源码+资源+Apple 补丁，--skip-* 不适用于它们。')
        print('\n===== iOS / macOS（各自 sync_from_windows.py；源码+资源+Apple 补丁）=====')
        for p in delegated:
            sync_delegated(p, args.dry_run)

    if args.dry_run:
        print('\nDRY-RUN：未写任何文件，也未执行资源同步脚本。')
        return 0

    if not args.skip_assets and direct:
        print('\n===== 官方资源 =====')
        for p in direct:
            if p == 'web':
                sync_web_assets()
            elif p == 'wechat':
                sync_wechat_assets()
            elif p == 'android':
                print('\n[android] 资源：直接镜像到 app/src/main/assets')
                sync_android_assets()

    print('\n完成。提示：iOS/macOS 已由各自 sync_from_windows.py 同步；资源同步后 Web 仍需 build.bat（或 deploy_github.bat）重新打包/发布；各端按需重建。')
    return 0


if __name__ == '__main__':
    sys.exit(main())
