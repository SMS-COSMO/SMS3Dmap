# -*- coding: utf-8 -*-
"""构建后处理 Emscripten 胶水层：
微信小游戏没有 DOM，Emscripten 用 document.querySelector('#canvas') 找画布会失败。
这里把 "#canvas" 直接映射到 Module.canvas，并给 document/window 的裸引用加保护。"""
import io, sys

p = sys.argv[1] if len(sys.argv) > 1 else r'C:\project\WeChatProjects\SMS3Dmap\wasm\sms3dmap.js'
s = open(p, encoding='utf-8').read()
orig = s

s = s.replace(
    'var specialHTMLTargets=[0,document,window];',
    'var specialHTMLTargets=[0,(typeof document!=="undefined"?document:null),(typeof window!=="undefined"?window:null)];')
s = s.replace(
    'var domElement=specialHTMLTargets[target]||document.querySelector(target);',
    'var domElement=specialHTMLTargets[target]||(target==="#canvas"&&Module.canvas?Module.canvas:(typeof document!=="undefined"&&document.querySelector?document.querySelector(target):null));')

s = s.replace(
    '{requestAnimationFrame(func)}else{',
    '{globalThis.requestAnimationFrame(func)}else{')

if s == orig:
    print('WARN: glue patch 未命中任何锚点')
else:
    open(p, 'w', encoding='utf-8', newline='\n').write(s)
    print('glue patched')