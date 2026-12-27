# -*- coding: utf-8 -*-
"""把 Windows 端的引擎源码同步到小游戏工程（GBK -> UTF-8），保持单一源码真源。

用法：
    python native/sync_sources.py
"""
import os
import shutil
import sys

SRC_ROOT = r'C:\project\Visual_Studio\深中3D导航地图'
HERE = os.path.dirname(os.path.abspath(__file__))
DST = os.path.join(HERE, 'src')

TEXT_EXT = {'.h', '.hpp', '.c', '.cpp', '.cc', '.txt', '.json', '.md', '.txt'}

# 引擎本体（Windows 工程 SMS3Dmap/ 目录下）
FILES = [
    'SMS3Dmap.cpp',
    'renderAPI.h',
    'world_data.h',
    'CampusLight.h',
    'FrameBudget.h',
    'SceneTarget.h',
    'IOSControls.h',
    'concurrency.h',
    'NAVIGATION.h',
    'MVP.h',
    'upgraded_list.h',
    'Windows.h',
    'IME_inputer.h',
    'lz4.c',
    'lz4.h',
    'stb_image.h',
    'smol-atlas.cpp',
    'smol-atlas.h',
    'solar_track.cpp',
    'solar_track.hpp',
    'SolTrack.c',
    'SolTrack.h',
    '随机字符串.h',
]

# 公共头文件目录（bimap.hpp / json.hpp 等）
INCLUDE_DIRS = ['include', 'third_party']


def decode(data: bytes) -> str:
    for enc in ('utf-8', 'gb18030'):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    raise RuntimeError('无法解码')


def copy_one(src: str, dst: str) -> int:
    data = open(src, 'rb').read()
    ext = os.path.splitext(src)[1].lower()
    if ext in TEXT_EXT:
        text = decode(data)
        # 统一成 UTF-8（CRLF 保留，避免改变源码行尾）
        out = text.encode('utf-8')
    else:
        out = data
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, 'wb') as f:
        f.write(out)
    return len(out)


def main() -> int:
    if not os.path.isdir(SRC_ROOT):
        print('源码目录不存在: ' + SRC_ROOT)
        return 1
    if os.path.isdir(DST):
        shutil.rmtree(DST)
    os.makedirs(DST, exist_ok=True)
    total = 0
    missing = []
    for name in FILES:
        src = os.path.join(SRC_ROOT, 'SMS3Dmap', name)
        if not os.path.exists(src):
            missing.append(name)
            continue
        total += copy_one(src, os.path.join(DST, name))
    for d in INCLUDE_DIRS:
        src_dir = os.path.join(SRC_ROOT, d)
        if not os.path.isdir(src_dir):
            src_dir = os.path.join(SRC_ROOT, 'SMS3Dmap', d)
        if not os.path.isdir(src_dir):
            missing.append(d + '/')
            continue
        for root, _dirs, files in os.walk(src_dir):
            for fn in files:
                src = os.path.join(root, fn)
                rel = os.path.relpath(src, os.path.dirname(src_dir))
                total += copy_one(src, os.path.join(DST, rel))
    # WeChat (__EMSCRIPTEN__ without SMS_WEB) has no loadAsset(); CampusLight must use the ifstream fallback.
    cl = os.path.join(DST, 'CampusLight.h')
    if os.path.isfile(cl):
        t = open(cl, 'r', encoding='utf-8').read()
        t = t.replace('#if defined(SMS_IOS) || defined(__ANDROID__) || defined(__OHOS__) || defined(__EMSCRIPTEN__)',
                      '#if defined(SMS_IOS) || defined(__ANDROID__) || defined(__OHOS__) || defined(SMS_WEB)')
        # WebGL2 requires INVALIDATE_BUFFER/INVALIDATE_RANGE on glMapBufferRange; B10 used WRITE_BIT only (iOS native).
        t = t.replace('glMapBufferRange(GL_ARRAY_BUFFER,0,size,GL_MAP_WRITE_BIT)',
                      'glMapBufferRange(GL_ARRAY_BUFFER,0,size,GL_MAP_WRITE_BIT|GL_MAP_INVALIDATE_BUFFER_BIT)')
        open(cl, 'w', encoding='utf-8', newline='').write(t)
    print('同步完成: %d 个文件, %.2f MB -> %s' % (
        len(FILES) - len(missing), total / 1024 / 1024, DST))
    if missing:
        print('缺失: ' + ', '.join(missing))
    return 0


if __name__ == '__main__':
    sys.exit(main())
