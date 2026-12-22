#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 Windows 工程里的官方数据资源同步到网页版 assets/。

默认源目录：C:\\project\\Visual_Studio\\深中3D导航地图\\SMS3Dmap
同步内容：location.txt、location_anchors.json、preload_chars.txt、
          region/、shaders/、textures/。
字体：Windows 的完整 freetype/simhei.ttf 会同步到 tools/fonts/simhei-full.ttf，
      并自动重新生成 assets/freetype/simhei.ttf 子集（需要 fontTools）。
不会复制 player_data.json（网页版不再内置玩家存档，首次运行由程序自行创建）。

同步后执行 deploy_github.bat 即可重新打包并发布。
"""
from __future__ import annotations

import argparse
import hashlib
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / 'assets'
DEFAULT_SOURCE = ROOT.parent.parent / 'Visual_Studio' / '深中3D导航地图' / 'SMS3Dmap'
FALLBACK_SOURCE = ROOT.parent.parent / 'Visual_Studio' / 'SMS3Dmap'

FILE_MAPPINGS = [
    ('location.txt', 'location.txt'),
    ('location_anchors.json', 'location_anchors.json'),
    ('preload_chars.txt', 'preload_chars.txt'),
]
DIR_MAPPINGS = ['region', 'shaders', 'textures']
FULL_FONT_DST = ROOT / 'tools' / 'fonts' / 'simhei-full.ttf'


def sha256(path: Path) -> bytes:
    return hashlib.sha256(path.read_bytes()).digest()


def resolve_source(explicit: str | None) -> Path:
    if explicit:
        candidate = Path(explicit).expanduser().resolve()
        if not candidate.is_dir():
            raise SystemExit(f'Source directory not found: {candidate}')
        return candidate
    for candidate in (DEFAULT_SOURCE, FALLBACK_SOURCE):
        if (candidate / 'location.txt').is_file() and (candidate / 'region').is_dir():
            return candidate
    raise SystemExit(
        f'Windows project not found. Tried:\n  {DEFAULT_SOURCE}\n  {FALLBACK_SOURCE}\n'
        'Use --source to specify the Windows project directory.'
    )


def sync_file(src: Path, dst: Path, convert_utf8: bool = False) -> str:
    if not src.is_file():
        return 'missing'
    data = src.read_bytes()
    if convert_utf8:
        try:
            data.decode('utf-8')
        except UnicodeDecodeError:
            try:
                converted = data.decode('gb18030').encode('utf-8')
                print(f'  [encoding] {src} is not UTF-8; converted from GB18030 to UTF-8')
                data = converted
            except UnicodeDecodeError:
                print(f'  [warn] {src} is neither UTF-8 nor GB18030; copied as-is')
    existed = dst.is_file()
    if existed and dst.read_bytes() == data:
        return 'unchanged'
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(data)
    return 'updated' if existed else 'added'


def sync_dir(src: Path, dst: Path) -> dict:
    result = {'added': [], 'updated': [], 'deleted': [], 'skipped': []}
    if not src.is_dir():
        print(f'  [warn] source directory missing: {src}')
        return result
    src_files = {p.relative_to(src).as_posix(): p for p in sorted(src.rglob('*')) if p.is_file()}
    dst_files = {p.relative_to(dst).as_posix(): p for p in sorted(dst.rglob('*')) if p.is_file()} if dst.is_dir() else {}

    for rel, src_file in src_files.items():
        dst_file = dst / rel
        if rel not in dst_files:
            dst_file.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src_file, dst_file)
            result['added'].append(rel)
        elif sha256(src_file) != sha256(dst_file):
            shutil.copy2(src_file, dst_file)
            result['updated'].append(rel)
    for rel in sorted(set(dst_files) - set(src_files)):
        (dst / rel).unlink()
        result['deleted'].append(rel)
    # remove empty directories
    if dst.is_dir():
        for directory in sorted((p for p in dst.rglob('*') if p.is_dir()), key=lambda p: len(p.parts), reverse=True):
            try:
                directory.rmdir()
            except OSError:
                pass
    return result


def main():
    parser = argparse.ArgumentParser(description='Sync official data assets from the Windows project into web/assets.')
    parser.add_argument('--source', help='Windows project directory (default: C:\\project\\Visual_Studio\\深中3D导航地图\\SMS3Dmap)')
    args = parser.parse_args()
    source = resolve_source(args.source)
    print(f'Source : {source}')
    print(f'Target : {ASSETS}')

    for src_rel, dst_rel in FILE_MAPPINGS:
        src = source / src_rel
        dst = ASSETS / dst_rel
        status = sync_file(src, dst, convert_utf8=(src_rel == 'location.txt'))
        if status == 'missing':
            print(f'  [warn] missing in source, skipped: {src_rel}')
        elif status != 'unchanged':
            print(f'  [{status}] {src_rel}')
        else:
            print(f'  [unchanged] {src_rel}')

    # 字体：完整字体只作为子集生成源，绝不直接放进 assets/。
    win_font = source / 'freetype' / 'simhei.ttf'
    font_status = sync_file(win_font, FULL_FONT_DST)
    if font_status == 'missing':
        print('  [warn] missing in source, skipped: freetype/simhei.ttf')
    elif font_status != 'unchanged':
        print(f'  [{font_status}] tools/fonts/simhei-full.ttf')
        print('  [info] full font changed, regenerating subset font...')
        result = subprocess.run([sys.executable, str(ROOT / 'tools' / 'subset_font.py')])
        if result.returncode != 0:
            raise SystemExit(
                'Full font changed but subset generation failed. '
                'Install fontTools (python -m pip install fonttools) and run '
                'python tools/subset_font.py manually.'
            )
    else:
        print('  [unchanged] tools/fonts/simhei-full.ttf')

    for dir_rel in DIR_MAPPINGS:
        stats = sync_dir(source / dir_rel, ASSETS / dir_rel)
        print(f'  [{dir_rel}] added={len(stats["added"])} updated={len(stats["updated"])} deleted={len(stats["deleted"])}')
        for rel in (stats['added'] + stats['updated'] + stats['deleted'])[:20]:
            print(f'    {rel}')
        if len(stats['added'] + stats['updated'] + stats['deleted']) > 20:
            print('    ...')

    # 玩家存档不属于官方数据：网页版不内置，也不从 Windows 同步。
    if (source / 'player_data.json').is_file():
        print('  [note] player_data.json is intentionally not synced or packaged; the web build creates it on first run.')

    print('Done. Next: run deploy_github.bat to build and publish, or inspect changes first.')


if __name__ == '__main__':
    main()
