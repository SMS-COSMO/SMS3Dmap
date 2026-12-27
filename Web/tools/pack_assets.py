#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把网页版资源拆成两个 LZMA 资源包。

build/web-assets.lzma         基础包：启动时预加载并解压，始终可用。
build/web-enhanced.lzma       增强画质扩展包：只包含Campus/Joinery着色器和textures/campus；
                              默认不加载，只有用户主动开启增强画质时才由网页下载。

两个包使用同一 SMS3DARC v1 容器；shaders/textures/freetype 解压到根目录，官方数据在 /bundle/。
基础包额外带 /bundle/data_version.txt（官方数据同步版本）与
/bundle/web-enhanced.version（本地已下载增强包的失效标记）。
"""
from pathlib import Path
import hashlib
import lzma
import struct
import sys
import time

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / 'assets'
OUT = ROOT / 'build' / 'web-assets.lzma'
OUT_ENHANCED = ROOT / 'build' / 'web-enhanced.lzma'
MAGIC = b'SMS3DARC'
VERSION = 1
ENHANCED_SHADER_PREFIXES = ('Campus', 'Joinery')

MAPPINGS = [
    (ASSETS / 'location.txt', '/bundle/location.txt'),
    (ASSETS / 'location_anchors.json', '/bundle/location_anchors.json'),
    (ASSETS / 'region', '/bundle/region'),
    (ASSETS / 'preload_chars.txt', '/preload_chars.txt'),
    (ASSETS / 'shaders', '/shaders'),
    (ASSETS / 'textures', '/textures'),
    (ASSETS / 'freetype', '/freetype'),
]


def is_enhanced_shader(name: str) -> bool:
    return name.startswith(ENHANCED_SHADER_PREFIXES)


def collect_base():
    entries = []
    for src, dst in MAPPINGS:
        if not src.exists():
            raise SystemExit(f'缺少资源: {src}')
        if src.is_dir():
            for f in sorted(src.rglob('*')):
                if not f.is_file():
                    continue
                rel = f.relative_to(src).as_posix()
                # Campus*/Joinery* 着色器与 textures/campus 只随增强画质扩展包发布。
                if src == ASSETS / 'shaders' and is_enhanced_shader(f.name):
                    continue
                if src == ASSETS / 'textures' and rel.split('/', 1)[0] == 'campus':
                    continue
                entries.append((f, dst.rstrip('/') + '/' + rel))
        else:
            entries.append((src, dst))
    return entries


def collect_enhanced():
    entries = []
    shaders = ASSETS / 'shaders'
    for f in sorted(shaders.rglob('*')):
        if f.is_file() and is_enhanced_shader(f.name):
            entries.append((f, '/shaders/' + f.relative_to(shaders).as_posix()))
    campus = ASSETS / 'textures' / 'campus'
    if not campus.is_dir():
        raise SystemExit(f'缺少增强画质资源目录: {campus}')
    for f in sorted(campus.rglob('*')):
        if f.is_file():
            entries.append((f, '/textures/campus/' + f.relative_to(campus).as_posix()))
    return entries


def content_version(entries, prefix='data-'):
    digest = hashlib.sha256()
    for src, dst in entries:
        digest.update(dst.encode('utf-8'))
        digest.update(b'\0')
        digest.update(src.read_bytes())
        digest.update(b'\0')
    return prefix + digest.hexdigest()[:16]


def write_archive(entries, extras, out: Path, label: str):
    started = time.time()
    all_entries = list(entries) + list(extras)
    payload = bytearray()
    payload += MAGIC
    payload += struct.pack('<II', VERSION, len(all_entries))
    for src, dst in entries:
        data = src.read_bytes()
        target = dst.encode('utf-8')
        if len(target) > 0xFFFF:
            raise SystemExit(f'路径过长: {dst}')
        payload += struct.pack('<HI', len(target), len(data))
        payload += target
        payload += data
    for dst, data in extras:
        target = dst.encode('utf-8')
        if len(target) > 0xFFFF:
            raise SystemExit(f'路径过长: {dst}')
        payload += struct.pack('<HI', len(target), len(data))
        payload += target
        payload += data

    compressed = lzma.compress(bytes(payload), format=lzma.FORMAT_ALONE,
                               preset=9 | lzma.PRESET_EXTREME)
    # 先在 Python 生成的未知大小流上自检，再改成 C++ 需要的已知原始大小。
    if lzma.decompress(compressed, format=lzma.FORMAT_ALONE) != bytes(payload):
        raise SystemExit(f'{label} LZMA 自检失败')
    # Python 的 FORMAT_ALONE 把原始大小写成未知（8 个 FF）；C++ 需要已知大小。
    compressed = compressed[:5] + struct.pack('<Q', len(payload)) + compressed[13:]
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(compressed)
    print(f'[pack] {label}: {len(all_entries)} files, raw {len(payload):,} bytes -> '
          f'LZMA {len(compressed):,} bytes, {time.time()-started:.1f}s -> {out}')
    return len(compressed)


def main():
    base_entries = collect_base()
    enhanced_entries = collect_enhanced()
    data_version = content_version(base_entries, 'data-')
    enhanced_version = content_version(enhanced_entries, 'enh-')
    base_extra = [
        ('/bundle/data_version.txt', data_version.encode('ascii')),
        ('/bundle/web-enhanced.version', enhanced_version.encode('ascii')),
    ]
    write_archive(base_entries, base_extra, OUT, 'base')
    write_archive(enhanced_entries, [], OUT_ENHANCED, 'enhanced')
    print(f'[pack] data_version={data_version}, enhanced_version={enhanced_version}, '
          f'base={len(base_entries)} enhanced={len(enhanced_entries)} entries')


if __name__ == '__main__':
    main()
