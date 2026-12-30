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
"""Compile the two Vulkan shaders with a caller-provided shaderc shared library."""
from pathlib import Path
import sys, ctypes as c, struct
here=Path(__file__).resolve().parents[1]/'vulkan'
out=Path(sys.argv[2] if len(sys.argv)>2 else 'build')
out.mkdir(exist_ok=True,parents=True)
shader=c.CDLL(str(Path(sys.argv[1]).resolve()))
ptr=c.c_void_p
def api(name,ret,*args):
    f=getattr(shader,'shaderc_'+name)
    f.argtypes=args
    f.restype=ret
    return f
compiler=api('compiler_initialize',ptr)()
assert compiler
with (out/'shaders.h').open('w') as h:
    for kind,name in enumerate(['vert','frag']):
        src=(here/('veil.'+name)).read_bytes()
        res=api('compile_into_spv',ptr,ptr,c.c_char_p,c.c_size_t,c.c_int,c.c_char_p,c.c_char_p,ptr)(compiler,src,len(src),kind,name.encode(),b'main',None)
        if api('result_get_compilation_status',c.c_int,ptr)(res):
            raise RuntimeError(api('result_get_error_message',c.c_char_p,ptr)(res))
        n=api('result_get_length',c.c_size_t,ptr)(res)
        data=c.string_at(api('result_get_bytes',ptr,ptr)(res),n)
        h.write('static const uint32_t '+name+'[]={'+','.join(hex(i[0]) for i in struct.iter_unpack('<I',data))+'};\n')
        api('result_release',None,ptr)(res)
api('compiler_release',None,ptr)(compiler)
