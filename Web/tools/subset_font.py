#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""从完整 SimHei 字体生成网页版使用的常用字子集 TTF。

字符集 = 项目源码/资源配置/点位里的全部字符 + ASCII 可打印字符 + 完整 GB2312 字符集。
生成的子集保留 FreeType SDF 所需的基础表，去掉 OpenType 排版、竖排等本项目不用的表。

依赖：fontTools（pip install fonttools）。运行：python tools/subset_font.py
"""
from pathlib import Path
import lzma
import sys

ROOT = Path(__file__).resolve().parent.parent
FULL_FONT = ROOT / 'tools' / 'fonts' / 'simhei-full.ttf'
OUT_FONT = ROOT / 'assets' / 'freetype' / 'simhei.ttf'

SOURCE_FILES = [ROOT / 'index.html']
for _p in sorted((ROOT / 'src').iterdir()):
    if _p.suffix.lower() in ('.h', '.hpp', '.cpp', '.c') and _p.name not in (
        'json.hpp', 'stb_image.h', 'lz4.c', 'lz4.h', 'SolTrack.c', 'SolTrack.h',
    ):
        SOURCE_FILES.append(_p)


def collect_chars():
    chars = set()
    for p in (ROOT / 'assets' / 'preload_chars.txt', ROOT / 'assets' / 'location.txt'):
        chars |= set(p.read_text(encoding='utf-8'))
    for p in SOURCE_FILES:
        chars |= set(p.read_text(encoding='utf-8', errors='ignore'))
    chars |= {chr(c) for c in range(0x20, 0x7F)}
    # 完整 GB2312（含 6763 个汉字以及常用符号、全角标点、假名、希腊/西里尔字母）
    for hi in range(0xA1, 0xF8):
        for lo in range(0xA1, 0xFF):
            try:
                chars.add(bytes([hi, lo]).decode('gb2312'))
            except UnicodeDecodeError:
                pass
    return chars


def main():
    try:
        from fontTools import subset
    except ImportError:
        raise SystemExit('需要 fontTools：请先运行 python -m pip install fonttools')
    if not FULL_FONT.is_file():
        raise SystemExit(f'找不到完整字体：{FULL_FONT}')

    chars = collect_chars()
    options = subset.Options()
    options.layout_features = []
    options.name_IDs = ['*']
    options.name_languages = ['*']
    options.notdef_outline = True
    options.recommended_glyphs = True
    options.glyph_names = True
    options.symbol_cmap = True
    options.legacy_cmap = True
    options.drop_tables = [
        'DSIG', 'meta', 'GSUB', 'GPOS', 'GDEF',
        'vhea', 'vmtx', 'VORG', 'BASE', 'JSTF', 'MATH', 'STAT', 'gasp',
    ]

    font = subset.load_font(str(FULL_FONT), options)
    cmap = font.getBestCmap()
    available = {chr(cp) for cp in cmap}
    wanted = chars & available
    missing = chars - available

    subsetter = subset.Subsetter(options=options)
    subsetter.populate(text=''.join(sorted(wanted)))
    subsetter.subset(font)

    OUT_FONT.parent.mkdir(parents=True, exist_ok=True)
    tmp = OUT_FONT.with_suffix('.tmp.ttf')
    subset.save_font(font, str(tmp), options)
    font.close()
    tmp.replace(OUT_FONT)

    data = OUT_FONT.read_bytes()
    compressed = lzma.compress(data, format=lzma.FORMAT_ALONE, preset=9 | lzma.PRESET_EXTREME)
    full_size = FULL_FONT.stat().st_size
    print(f'字符集: {len(chars)} 个，字体中可用: {len(wanted)} 个，原字体缺失: {len(missing)} 个')
    print(f'子集字体: {len(data):,} 字节（原字体 {full_size:,} 字节，{len(data) / full_size * 100:.1f}%）')
    print(f'LZMA 预估: {len(compressed):,} 字节（原字体 LZMA 约 4,308,533 字节）')
    print(f'输出: {OUT_FONT}')
    if missing:
        sample = ''.join(sorted(missing)[:30])
        print('原字体本身不包含的字符示例:', ascii(sample))


if __name__ == '__main__':
    main()
