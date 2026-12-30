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
"""Bake periodic noise fields as raw RGBA for the in-game smoke shader."""
from pathlib import Path
import sys
import numpy as np
def sat(t):return np.clip(t,0.,1.)
def smooth(t):
    t=sat(t)
    return t*t*(3.-2.*t)
def noise(x,y,t,s):
    a=(np.floor(x)).astype(np.int32); b=(np.floor(y)).astype(np.int32)
    f=smooth(x-a);g=smooth(y-b)
    cos=np.cos(2*np.pi*t)
    sin=np.sin(2*np.pi*t)
    def n(i,j):
        k=table[(b+j)&127,(a+i)&127,s]
        return k[...,0]*cos+k[...,1]*sin
    return (n(0,0)*(1-f)+n(1,0)*f)*(1-g)+(n(0,1)*(1-f)+n(1,1)*f)*g
table=np.random.default_rng(142).normal(size=(128,128,6,2)).astype('f')*.62
y,x=np.mgrid[0:160,0:96].astype('f')
h=(122-y)/121
x=(x-47.5)/46
def flow(x,y,t,s,period):
    u=(t*period)%1
    # two overlapping advected fields, each dissolving at the loop seam
    return noise(x,y-u,t,s)*(1-smooth(u))+noise(x,y+1-u,t,s)*smooth(u)
def bake(k,t):
    a=flow(x*1.45,h*2.6,t,0,2)
    b=flow(x*2.3,h*3.3,t,1,3)
    u=x+(.09+.24*h)*a+.12*b
    v=h+.072*b
    curl=flow(4*u,5*v,t,2,4)
    w=u+.105*curl
    p=flow(w*4.7,v*(5.2 if k==1 else 2.9),t,3,3)
    q=flow(10*w+0.4*p,v*8,t,4,6)
    n=flow(23*w+.9*p,v*15,t,5,9)
    detail=.53*p+.24*q+.11*n
    foot=smooth((h+.28+.067*detail)*2.95)
    mask=foot*smooth((1-h)*4)*smooth((1-np.abs(x))*4.6)
    if k==0:
        f=1.03-1.4*h-1.57*np.abs(w)+.66*detail+.12*a+.09*n
        flame=smooth((f+.05)*6)
        edge=np.exp(-((f-.074)*10)**2)
        rim=edge*(.66+.32*q)+smooth((f-.26)*1.7)*.54
        power=sat(rim*(.92+.36*p+.14*n)+.06)
        den=flame*.80+smooth((f+.4)*2.6)*.25
        rgb=[6+246*power,3+81*power**2,9+22*power**2]
    elif k==1:
        f=1.05-h*1.16-np.abs(w)*1.34+.36*(a+detail)+.11*b
        den=smooth((f+.16)*1.8)*(.79+.13*detail)
        power=sat(.15-.40*detail+.65*np.exp(-((f-.15)*4.1)**2)+.13*a+.23*q)
        rgb=[7+126*power**1.8,3+72*power**2,13+154*power**1.63]
    else:
        f=.80-h*1.1-1.45*np.abs(w)+.32*detail+.19*a
        strand=flow(10*w+.32*q,v*3,t,0,4)+.37*n
        edge=np.exp(-((f-.19)*8)**2)
        power=sat(.035+.94*smooth((strand+.49)*1.25)*edge+smooth((.41-h)*2.3)*smooth((strand+.1)*1.5))
        den=smooth((f+.31)*2.4)*.93
        rgb=[6+245*power,2+20*power**2,7+39*power]
    return np.stack([*rgb,255*sat(den*mask)],-1).astype(np.uint8)

def native_atlas(sheet):
    assert len(sheet)==768*3840*4
    data=bytearray(sheet[640*768*4:1280*768*4])
    # The shader normally extracts a smoke mask from B and A and chooses a palette.
    # Use a neutral RGBA mask with ordinary per-vertex tint for native rendering.
    for i in range(0,len(data),4):
        x=min(1.,data[i+2]/150.)
        tone=int(65+190*x*x)
        data[i]=data[i+1]=data[i+2]=tone
    return data+b'\xff'*(768*4*4)

def burst(k,px):
    r,g,b,a=px.astype('f').transpose((2,0,1))/255.
    if k==0:
        u=sat(r*1.15+.13)
        rgb=(.07+1.52*u,.009+.86*u**1.65,.022+.29*u**3)
    elif k==1:
        u=sat(b*1.45+.085)
        m=np.exp(-((u-.68)*5)**2)
        rgb=(.08+.77*u**1.45+.27*m,.018+.58*u**2,.13+1.53*u)
    else:
        u=sat(r*1.13+.13)
        rgb=(.09+1.88*u,.002+.30*u**2,.069+.66*u**1.35)
    return (255*sat(np.stack([*rgb,a*1.32],axis=-1))).astype('uint8')
if __name__=='__main__':
    buf=np.empty((24,160,8,96,4),np.uint8)
    for n in range(96):
        raw=bake(n//32,n%32/32)
        buf[n//8,:,n%8]=raw
        buf[12+n//8,:,n%8]=burst(n//32,raw)
    d=Path(sys.argv[1] if len(sys.argv)>1 else "build/assets")
    d.mkdir(exist_ok=True,parents=True)
    (d/"smoke.bin").write_bytes(buf.tobytes())
    (d/"native655.bin").write_bytes(native_atlas(buf.tobytes()))
