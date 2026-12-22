#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把网页版初始资源打包并用 LZMA（最高压缩率）压缩成 web-assets.lzma。
编译前由 build.bat 调用；运行时由 C++（LzmaDec.c）解压回 Emscripten 内存文件系统。
容器格式（解压后）：
  magic "SMS3DARC" (8 bytes)
  uint32 version = 1
  uint32 entry_count
  重复 entry_count 次：uint16 path_len, uint32 data_len, path(UTF-8), data
最外层文件使用 LZMA_ALONE 格式（5 字节属性 + 8 字节小端原始长度 + 压缩流）。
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
MAGIC = b'SMS3DARC'
VERSION = 1

MAPPINGS = [
    (ASSETS / 'location.txt', '/bundle/location.txt'),
    (ASSETS / 'location_anchors.json', '/bundle/location_anchors.json'),
    (ASSETS / 'region', '/bundle/region'),
    (ASSETS / 'preload_chars.txt', '/preload_chars.txt'),
    (ASSETS / 'shaders', '/shaders'),
    (ASSETS / 'textures', '/textures'),
    (ASSETS / 'freetype', '/freetype'),
]

DATA_VERSION_PATH = '/bundle/data_version.txt'


def collect():
    entries = []
    for src, dst in MAPPINGS:
        if not src.exists():
            raise SystemExit(f'缺少资源: {src}')
        if src.is_dir():
            for f in sorted(src.rglob('*')):
                if not f.is_file():
                    continue
                rel = f.relative_to(src).as_posix()
                entries.append((f, dst.rstrip('/') + '/' + rel))
        else:
            entries.append((src, dst))
    return entries


def data_version_for(entries):
    """对官方数据内容做哈希；网页端据此决定是否需要把新数据同步给老用户。"""
    digest = hashlib.sha256()
    for src, dst in entries:
        digest.update(dst.encode('utf-8'))
        digest.update(b'\0')
        digest.update(src.read_bytes())
        digest.update(b'\0')
    return 'data-' + digest.hexdigest()[:16]


def main():
    entries = collect()
    data_version = data_version_for(entries)
    total_entries = len(entries) + 1  # 额外写入 /bundle/data_version.txt
    payload = bytearray()
    payload += MAGIC
    payload += struct.pack('<II', VERSION, total_entries)
    for src, dst in entries:
        data = src.read_bytes()
        target = dst.encode('utf-8')
        if len(target) > 0xFFFF:
            raise SystemExit(f'路径过长: {dst}')
        payload += struct.pack('<HI', len(target), len(data))
        payload += target
        payload += data
    version_data = data_version.encode('ascii')
    version_path = DATA_VERSION_PATH.encode('utf-8')
    payload += struct.pack('<HI', len(version_path), len(version_data))
    payload += version_path
    payload += version_data

    started = time.time()
    compressed = lzma.compress(bytes(payload), format=lzma.FORMAT_ALONE,
                               preset=9 | lzma.PRESET_EXTREME)
    elapsed = time.time() - started
    # 自检：Python 生成的流以“未知大小 + 结束标记”写出，先确认能还原原容器。
    if lzma.decompress(compressed, format=lzma.FORMAT_ALONE) != bytes(payload):
        raise SystemExit('LZMA 自检失败')
    # Python 的 FORMAT_ALONE 把原始大小写成未知（8 个 FF）。
    # 这里改成真实大小，C++ 的 lzma::decompress_alone 只接受已知大小；
    # 流末尾的 LZMA 结束标记保留，LzmaDec 会按已知大小解码并校验结束标记。
    compressed = compressed[:5] + struct.pack('<Q', len(payload)) + compressed[13:]

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(compressed)
    print(f'[pack] {total_entries} files, data_version={data_version}, raw {len(payload):,} bytes -> '
          f'LZMA {len(compressed):,} bytes ({len(compressed) / len(payload) * 100:.1f}%), '
          f'{elapsed:.1f}s -> {OUT}')


if __name__ == '__main__':
    main()
