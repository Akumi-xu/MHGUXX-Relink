# Copyright (c) 2026 xixiyii
# Xianjue FX is licensed under Mulan PSL v2.
# You can use this software according to the terms and conditions of the Mulan
# PSL v2.
# You may obtain a copy of Mulan PSL v2 at:
#          http://license.coscl.org.cn/MulanPSL2
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY
# KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
# NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
# See the Mulan PSL v2 for more details.
"""Windows x64 source build. Dependencies stay outside the source tree."""
import argparse
from pathlib import Path
from subprocess import run
import sys, os, shutil

def build():
    p=argparse.ArgumentParser()
    p.add_argument('--zig', default='zig')
    p.add_argument('--sdk',type=Path,help='Relink runtime directory with mod_native.h')
    p.add_argument('--shaderc',type=Path)
    p.add_argument('--vulkan',type=Path,help='Vulkan-Headers include directory')
    p.add_argument('--atlas',action='store_true')
    a=p.parse_args()
    if bool(a.shaderc)!=bool(a.vulkan):
        p.error('provide both --shaderc and --vulkan')
    if a.shaderc and not a.sdk:
        p.error('depth mode requires --sdk')
    root=Path(__file__).resolve().parent
    cc=[shutil.which(a.zig) or str(Path(a.zig).resolve()),'cc','-std=c11']
    sdk=['-I',a.sdk.resolve()] if a.sdk else []
    vk=['-I',a.vulkan.resolve()] if a.vulkan else []
    shader=a.shaderc.resolve() if a.shaderc else None
    os.chdir(root)
    out=Path('build')
    out.mkdir(exist_ok=True)
    def call(*cmd):
        run(cmd,check=True)
    def test(name,*extra):
        exe=out/(name+'.exe')
        call(*cc,'-O1','-Wall','-Wextra','-Werror','-Iinclude',*extra,
             'src/xjfx.c','tests/'+name+'.c','-o',exe)
        call(exe.resolve())
    test('test')
    if a.sdk:
        test('relink',*sdk,'-Iexamples/relink')
        test('body',*sdk,'-Iexamples/relink')
    if a.atlas or a.sdk or vk:
        call(sys.executable,'-B','tools/atlas.py')
    if a.sdk:
        for name,ini in [('preview','mod'),('glavenus','glavenus')]:
            src=Path('examples/relink')
            mod=out/'runtime_mods'/('xianjue-fx-'+('demo' if name=='preview' else name))
            (mod/'assets').mkdir(parents=True,exist_ok=True)
            call(*cc,'-O2','-s','-shared','-Iinclude',*sdk,'src/xjfx.c',src/(name+'.c'),'-o',mod/'xjfx.dll')
            shutil.copyfile(src/(ini+'.ini'),mod/'mod.ini')
            shutil.copyfile(out/'assets/native655.bin',mod/'assets/native655.bin')
    if a.sdk and vk:
        mod=out/'runtime_mods/xianjue-fx-glavenus'
        folder=mod/'depth'
        folder.mkdir(exist_ok=True)
        blob=(out/'assets/smoke.bin').read_bytes()
        assert len(blob)==768*3840*4
        half=len(blob)//2
        for side in range(2):
            (mod/'assets'/f'smoke{side}.bin').write_bytes(blob[side*half:(side+1)*half])
        call(sys.executable,'-B','tools/shaders.py',shader,out/'relink')
        call(*cc,'-O2','-s','-shared',*vk,'-I','build/relink','vulkan/layer.c','-o',folder/'ridge_vk.dll')
        shutil.copyfile('vulkan/ridge.json',folder/'ridge.json')
        call(*cc,'-O2','-s','-municode','-Wl,--subsystem,windows','examples/relink/launcher.c','-luser32','-o',out/'XianjueFX.exe')
    print('Built',out.resolve())

if __name__=='__main__':
    build()
