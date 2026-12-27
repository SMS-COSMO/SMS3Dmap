"""Run the actual CampusLight resource loader against an offscreen Windows ANGLE context."""
import ctypes as c
import os
import re
import subprocess
import zipfile
from pathlib import Path
from export import ROOT,WORK

def build():
    tools=ROOT/'.tools'
    if not tools.exists():tools=ROOT.parent/'.tools'
    headers=next((tools/'sdk').glob('iPhoneOS*.sdk/System/Library/Frameworks/OpenGLES.framework/Headers'))
    glh=(headers/'ES3/gl.h').read_text('utf8')
    glh=glh.replace('#include <Availability.h>','').replace('#include <OpenGLES/OpenGLESAvailability.h>','#define OPENGLES_DEPRECATED(...)')
    glh=glh.replace('#include <OpenGLES/gltypes.h>',(headers/'gltypes.h').read_text('utf8'))
    (WORK/'test_gl.h').write_text(glh,encoding='utf8')
    (WORK/'zlib.h').write_text('typedef unsigned long uLongf;\nextern "C" int uncompress(unsigned char*, uLongf*,const unsigned char*,uLongf);\n#define Z_OK 0\n')
    src=(ROOT/'Shared/renderAPI.h').read_text('utf8')
    helper=src[src.index('void ErrorCheck('):src.index('string readShaderFile(')]
    helper+=src[src.index('GLuint LoadShader('):src.index('mat4 MVP_matrix()')]
    helper+=src[src.index('GLint GetUniformLocation('):src.index('void VertexAttribIPointer(')]
    helper+='namespace FaceBufPolicy {\n'+src[src.index('    inline bool has_extension('):src.index('#include "CampusLight.h"')]
    (WORK/'test_program.h').write_text(helper,encoding='utf8')
    imports=set(re.findall(r'\b(gl[A-Z]\w+)\b',helper+(ROOT/'Shared/CampusLight.h').read_text('utf8')+(ROOT/'Shared/SceneTarget.h').read_text('utf8')))
    imports.update(re.findall(r'\b(gl[A-Z]\w+)\(', (ROOT/'tools/visual/smoke.cpp').read_text('utf8')))
    (WORK/'GLES.def').write_text('LIBRARY libGLESv2.dll\nEXPORTS\n'+'\n'.join(sorted(imports))+'\n')
    (WORK/'z.def').write_text('LIBRARY zlib1.dll\nEXPORTS\nuncompress\n')
    setup=(WORK/'compile.bat').read_text('mbcs').splitlines()[1]
    lines=['@echo off',setup]
    for name in ('GLES','z'):
        lines.append(f'lib /nologo /def:build\\visual\\{name}.def /machine:x64 /out:build\\visual\\{name}.lib || exit /b 1')
    lines.append(r'cl.exe /nologo /utf-8 /std:c++20 /EHsc /O2 /LD /Ibuild\visual /IShared tools\visual\smoke.cpp build\visual\GLES.lib build\visual\z.lib /Fobuild\visual\smoke.obj /Febuild\visual\smoke.dll')
    (WORK/'smoke.bat').write_text('\n'.join(lines),encoding='mbcs')
    subprocess.run(['cmd.exe','/d','/c',r'build\visual\smoke.bat'],check=True,cwd=ROOT)

def validate():
    from angle import initialize,source,gl,check,checked
    initialize(160,90)
    bundle=zipfile.ZipFile(ROOT/'build/SMS3Dmap-B10-unsigned.ipa')
    allsrc=(ROOT/'Shared/renderAPI.h').read_text('utf8')+(ROOT/'Shared/CampusLight.h').read_text('utf8')
    pairs=re.findall(r'CreateProgram\([\w.]+,"([^"]+)","([^"]+)"\);',allsrc)
    assert len(pairs)==16
    for vert,frag in pairs:
        prog=gl.glCreateProgram()
        for ext,typ in [(vert,0x8B31),(frag,0x8B30)]:
            shader=gl.glCreateShader(typ)
            data=c.c_char_p(bundle.read('Payload/SMS3Dmap.app/MapData/shaders/'+ext))
            source(shader,1,c.byref(data),None)
            gl.glCompileShader(shader)
            check('Shader',shader,0x8B81)
            gl.glAttachShader(prog,shader)
            gl.glDeleteShader(shader)
        gl.glLinkProgram(prog)
        check('Program',prog,0x8B82)
        gl.glDeleteProgram(prog)
    checked()
    print('all',len(pairs),'shader programs linked from IPA')
    os.chdir(ROOT/'build/SMS3Dmap.app/MapData')
    zlib=c.WinDLL(r'C:\Program Files\Git\mingw64\bin\zlib1.dll')
    dll=c.CDLL(str(WORK/'smoke.dll'))
    result=dll.validate()
    if result:raise RuntimeError('native validation failed: '+str(result))
    print('Native loader: 3 on/off cycles, 9 tower visibility queries, day/night uniforms, 7 missing-file fallbacks, recovery and 4 draw distances passed')
if __name__=='__main__':
    build()
    validate()

