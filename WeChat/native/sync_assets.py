# -*- coding: utf-8 -*-
"""把 Windows 端的美术资源同步到小游戏工程（shaders / textures / region / 字体 / 文本）。

注意：微信开发者工具只打包 png/json/js/wasm 等已知类型，其它后缀会被静默丢弃，
所以同步后统一给自定义资源加 .png 后缀，运行期由 JS 映射回原名。
"""
import os, shutil

SRC = r'C:\project\Visual_Studio\深中3D导航地图\SMS3Dmap'
DST = r'C:\project\WeChatProjects\SMS3Dmap'

def sync_tree(name):
    s, d = os.path.join(SRC, name), os.path.join(DST, name)
    if os.path.isdir(d):
        shutil.rmtree(d)
    shutil.copytree(s, d)
    n = 0
    for root, _dirs, files in os.walk(d):
        for fn in files:
            p = os.path.join(root, fn)
            if not fn.endswith('.png'):
                os.rename(p, p + '.png')
                n += 1
            else:
                n += 1
    print('synced %s (%d files)' % (name, n))

def sync_file(name):
    src, dst = os.path.join(SRC, name), os.path.join(DST, name)
    shutil.copy2(src, dst + '.png')
    print('synced', name)

for d in ['shaders', 'textures', 'region']:
    sync_tree(d)
os.makedirs(os.path.join(DST, 'freetype'), exist_ok=True)
shutil.copy2(os.path.join(SRC, 'freetype', 'simhei.ttf'), os.path.join(DST, 'freetype', 'simhei.ttf.png'))
for f in ['preload_chars.txt', 'location.txt', 'location_anchors.json']:
    sync_file(f)
print('done')
