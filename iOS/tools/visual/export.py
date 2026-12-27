"""Reproduce iOS terrain geometry on a Windows host using the shared C++ mesher."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time
from PIL import Image

ROOT=Path(__file__).resolve().parents[2]
WORK=ROOT/'build/visual'
SRC=ROOT/'tools/visual'

def export():
    WORK.mkdir(parents=True,exist_ok=True)
    source=(ROOT/'Shared/world_data.h').read_text('utf8')
    blocks=re.findall(r'\{BlockType::(\w+),\s*"([^"]+)"',source)
    passes=[]
    for _,name in blocks[1:]:
        with Image.open(ROOT/'Resources/textures/block'/(name+'.png')) as tex:
            alpha=set(tex.convert('RGBA').getchannel('A').getdata())
        passes.append(0 if alpha=={255} else 1 if alpha<={0,255} else 2)
    (WORK/'blocks.json').write_text(json.dumps(blocks,ensure_ascii=False),'utf8')
    # Adapt only platform APIs and give the offline exporter access to the origin chunk.
    source=source.replace('_WIN32','_DISABLE_WINDOWS_UI').replace('#include<iconv.h>','').replace('#include <unistd.h>','')
    source=source.replace('localtime_r(&seconds,&local_time);','localtime_s(&local_time,&seconds);')
    start=source.index('inline string to_str(Encoding')
    source=source[:start]+source[start:].replace('#if defined(__EMSCRIPTEN__)','#if 1',2)
    source=source.replace('directory/path(name+chunk_extension)','directory/fs::u8path(name+chunk_extension)')
    source=source.replace('    void recal_chunk(ivec2 chunk) {','    void prepare_export(){calculating_chunk=ivec2(INT_MIN,INT_MIN);}\n    void recal_chunk(ivec2 chunk) {')
    (WORK/'world_data.h').write_text(source,encoding='utf8')
    shutil.copyfile(ROOT/'Shared/NAVIGATION.h',WORK/'NAVIGATION.h')
    vswhere=Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/Installer/vswhere.exe'
    vs=subprocess.check_output([vswhere,'-latest','-products','*','-requires','Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath'],text=True).strip()
    vsenv=Path(vs)/'VC/Auxiliary/Build/vcvars64.bat'
    commands=[
        '@echo off',f'call "{vsenv}" > nul || exit /b 1',
        r'cl.exe /nologo /utf-8 /O2 /Gy /DLZ4_HEAPMODE=1 /c Shared\lz4.c /Fobuild\visual\lz4.obj || exit /b 1',
        r'cl.exe /nologo /utf-8 /O2 /Gy /IShared /EHsc tools\visual\sky_decode.cpp /Fobuild\visual\sky_decode.obj /Febuild\visual\sky_decode.exe || exit /b 1',
        r'cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /Gy /Ibuild\visual /IShared /IiOS /IVendor\freetype\include tools\visual\export.cpp build\visual\lz4.obj /Fobuild\visual\export.obj /Febuild\visual\export.exe /link /OPT:REF /STACK:262144 || exit /b 1',
    ]
    (WORK/'compile.bat').write_text('\n'.join(commands),encoding='mbcs')
    subprocess.run(['cmd.exe','/d','/c',r'build\visual\compile.bat'],check=True,cwd=ROOT)
    subprocess.run([WORK/'sky_decode.exe'],cwd=ROOT,check=True)
    with tempfile.TemporaryDirectory(dir=WORK) as tmp:
        tmp=Path(tmp)
        shutil.copytree(ROOT/'Resources/region',tmp/'map/region')
        for attempt in range(8):
            try:
                subprocess.run([WORK/'export.exe'],input=' '.join(map(str,passes)).encode(),cwd=tmp,check=True)
                break
            except PermissionError:
                if attempt==7:raise
                time.sleep(1)
        for path in tmp.glob('*.bin'):
            path.replace(WORK/path.name)

if __name__=='__main__':
    export()
