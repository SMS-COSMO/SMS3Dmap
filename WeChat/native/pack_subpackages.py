# -*- coding: utf-8 -*-
"""资源分包打包脚本（幂等，资源始终从 Windows 源码树取）：

  pkgra/  <name>.cck.png      732 个区块（扁平放置：打包器会忽略分包内的子目录）
  pkgf1..3/ simhei.partN.png  字体三分片
  js/assets.js                运行期资源清单（目标路径 -> 包内路径）

注意：微信打包器只收 png/json/js/wasm 等已知后缀，且分包内的子目录会被忽略，
所以所有资源都加 .png 后缀并扁平存放；运行期由 JS 映射回原名写入 MEMFS。
"""
import os, json, shutil

ROOT = r'C:\project\WeChatProjects\SMS3Dmap'
SRC = r'C:\project\Visual_Studio\深中3D导航地图\SMS3Dmap'
SUBS = ['pkgra', 'pkgf1', 'pkgf2', 'pkgf3']

for n in SUBS:
    d = os.path.join(ROOT, n)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    open(os.path.join(d, 'game.js'), 'w', encoding='utf-8', newline='\n').write(
        '// 资源分包入口：仅作为静态资源容器，主包通过 readFileSync 读取。\n')

names = sorted(os.listdir(os.path.join(SRC, 'region')))
for n in names:
    shutil.copy2(os.path.join(SRC, 'region', n), os.path.join(ROOT, 'pkgra', n + '.png'))
print('region:', len(names))

import lzma
data = open(os.path.join(SRC, 'freetype', 'simhei.ttf'), 'rb').read()
_raw_len = len(data)
data = lzma.compress(data, format=lzma.FORMAT_ALONE, preset=9 | lzma.PRESET_EXTREME)
# Python 的 FORMAT_ALONE 会把“原始大小”写成未知（全 FF），这里补成真实大小，方便 C 端一次解压
data = data[:5] + _raw_len.to_bytes(8, 'little') + data[13:]
parts = 3
chunk = (len(data) + parts - 1) // parts
font = []
for i in range(parts):
    rel = 'pkgf%d/simhei.part%d.png' % (i + 1, i)
    open(os.path.join(ROOT, rel.replace('/', os.sep)), 'wb').write(data[i*chunk:(i+1)*chunk])
    font.append(rel)
print('font:', len(data), 'bytes in', parts, 'parts')

files = []
for name in sorted(os.listdir(os.path.join(ROOT, 'shaders'))):
    files.append(['shaders/' + name[:-4], 'shaders/' + name])
for root, _dirs, fs in os.walk(os.path.join(ROOT, 'textures')):
    for fn in sorted(fs):
        rel = os.path.relpath(os.path.join(root, fn), ROOT).replace('\\', '/')
        files.append([rel, rel])
for f in ['preload_chars.txt', 'location.txt', 'location_anchors.json']:
    files.append([f, f + '.png'])
for n in names:
    files.append(['region/' + n, 'pkgra/' + n + '.png'])

manifest = {'files': files, 'font': font, 'subpackages': SUBS}
open(os.path.join(ROOT, 'js', 'assets.js'), 'w', encoding='utf-8', newline='\n').write(
    '// 由 native/pack_subpackages.py 生成\nmodule.exports = ' + json.dumps(manifest, ensure_ascii=False) + ';\n')
json.dump(manifest, open(os.path.join(ROOT, 'tools', 'web', 'assets.json'), 'w', encoding='utf-8'), ensure_ascii=False)
print('manifest:', len(files), 'files')
