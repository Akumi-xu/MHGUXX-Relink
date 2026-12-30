/*
Copyright (c) 2026 xixiyii
Xianjue FX is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan
PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY
KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details.
*/
#undef NDEBUG
#include <assert.h>
#include "../examples/relink/glavenus.c"

/* Synthetic GU body records only. No files or live game process needed. */
static unsigned char ram[0x40000];
static int reads;
static int mock_read(const RmHostApi *api,uint32_t addr,void *out,int n){
    (void)api;
    assert(n>0&&n<=4096);reads++;
    if(addr==0x1a51fe0&&n==4){
        uint32_t list=0x10000;
        memcpy(out,&list,4);return 0;
    }
    if(addr>=sizeof ram||n>(int)(sizeof ram-addr))return -1;
    memcpy(out,ram+addr,n);return 0;
}
static void put(unsigned i,uint32_t value){memcpy(ram+i,&value,4);}
static void number(unsigned i,float value){memcpy(ram+i,&value,4);}
int main(void){
    RmHostApi mock={.guest_read_bytes=mock_read};
    host=&mock;
    RmMonsterViewV2 view={0};
    XjAttachment dst={0};
    unsigned q=0x11000,asset=0x21000,data=0x22000,bones=0x28000;
    put(0x10000+28,q);put(q+0x1428,0x20000);
    put(q+0x490,42);put(q+0x494,bones);put(q+0x75cc,asset);
    put(asset+100,data);put(asset+84,16+44*42);put(data,0x444442);
    put(data+4,0x20110219);put(data+8,42);number(q+96,1.25f);
    for(unsigned i=0;i<42;i++){
        unsigned j=bones+i*160,r=data+16+i*44;
        put(j+152,q);ram[j+147]=(unsigned char)i;
        number(j+76,1);number(j+64,(float)i);number(j+16,1);
        put(r,i);number(r+16,40);number(r+20,2);
    }
    assert(read_body(&dst,&view)==42&&reads>12);
    assert(dst.body[41].a.x==43&&dst.body[41].radius==50);
    put(data+16,0xffff);assert(read_body(&dst,&view)==41);
    put(data+8,43);assert(!read_body(&dst,&view));
    put(data+8,42);put(data+4,0);assert(!read_body(&dst,&view));
    put(data+4,0x20110219);put(q+0x490,385);assert(!read_body(&dst,&view));
    put(q+0x490,42);view.base.position[0]=900;
    assert(!read_body(&dst,&view));
    puts("PASS: 42 dynamic volumes / 4096-byte reads / malformed records / distant roots");
    return 0;
}
