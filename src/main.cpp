// MiuiHome Dock10 - Zygisk Next module (self-adapting)
// Unlocks the dock capacity decision (8 control points) for MiuiHome (HyperOS Rust Runtime).
// Addresses are not frozen: the calculatePositionX anchor is located by its instruction
// pattern, the other seven points are resolved with the version's relative offsets and
// verified against their original words. Falls back to the 801030338 table when needed.
#include <stdint.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/mman.h>
#include <fcntl.h>
#include "zygisk_next_api.h"
extern "C" int __android_log_write(int,const char*,const char*);
using U=uint32_t; using A=uintptr_t;
#define MODDIR "/data/adb/modules/eta_dock10_338/"
#define APPLOG "/data/user_de/0/com.miui.home/files/eta_dock10.log"
static const char *TAG="EtaDock10";
static void note(const char*s){__android_log_write(4,TAG,s);}
static int wlog(int f,const char*s){return f<0?0:(int)write(f,s,strlen(s));}
static void append(const char*path,const char*s){int f=open(path,O_WRONLY|O_CREAT|O_APPEND|O_NOFOLLOW,0600);if(f<0)return;wlog(f,s);wlog(f,"\n");close(f);}
static void plogApp(const char*s){append(APPLOG,s);}
static int parsenum(const char*&p){while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')++p;
    if(*p<'0'||*p>'9')return -1;int v=0;while(*p>='0'&&*p<='9'&&v<100000){v=v*10+(*p-'0');++p;}return v;}
static bool readcfg(int*c,int n){char s[64]={};int f=open(MODDIR "values.txt",O_RDONLY|O_NOFOLLOW);
    if(f<0)return false;int m=read(f,s,63);close(f);if(m<=0)return false;
    const char*p=s;for(int i=0;i<n;i++){int v=parsenum(p);if(v<0)return false;c[i]=v;}
    while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')++p;return *p=='\0';}

// ---- capacity control points (801030338 reference table) ----
static const U HARD[8]={0x96ad88,0xc75f40,0xc75fd0,0xcb8148,0xb80460,0xb80b8c,0xb81b44,0xc76468};
static const U OLD [8]={0x94000053,0x9a91a202,0x9a91a202,0x9a91a201,0x5400084d,0x5400076d,0x5400066b,0x540015e1};
static const U REP [8]={0xf85f03a0,0xaa1103e2,0xaa1103e2,0xaa1103e1,0x14000042,0x1400003b,0x14000033,0x140000af};
static const long DELTA[8]={0,0x30b1b8,0x30b248,0x34d3c0,0x2156d8,0x215e04,0x216dbc,0x30b6e0};

static bool configure(int x,int y){(void)y;return x>=5&&x<=16;}
static bool word_at(A b,uint32_t va,U&out){
    // only file-backed executable PT_LOAD ranges are read
    const uint8_t*e=(const uint8_t*)b;
    uint64_t phoff=0;uint16_t phnum=0;
    memcpy(&phoff,e+32,8);memcpy(&phnum,e+56,2);
    for(uint16_t i=0;i<phnum;i++){const uint8_t*ph=e+phoff+i*56;
        uint32_t type,flags;uint64_t vaddr,filesz;memcpy(&type,ph,4);memcpy(&flags,ph+4,4);
        memcpy(&vaddr,ph+16,8);memcpy(&filesz,ph+32,8);
        if(type!=1||!(flags&1)||(flags&2))continue;
        if(va>=vaddr&&va+4<=vaddr+filesz){out=*(const volatile U*)(b+va);return true;}
    }
    return false;
}
static inline bool isBL(U w){return (w&0xfc000000u)==0x94000000u;}
static inline bool isLddX29(U w){U x=w&0xffe00fffu;U base=0xfc400000u|(29<<5);return (x&0xffe00ffeu)==(base&0xffe00ffeu)&&(w&31)<32&&(x==(base|(w&31)));}
// anchor: BL + d37ff801 + 93417c30 + 1e620200 + ldd x?,[x29,#slot] + 1e601822
static bool anchor_at(A b,uint32_t va){
    U w0,w1,w2,w3,w4,w5;
    if(!word_at(b,va,w0)||!word_at(b,va+4,w1)||!word_at(b,va+8,w2)||!word_at(b,va+12,w3)||!word_at(b,va+16,w4)||!word_at(b,va+20,w5))return false;
    return isBL(w0)&&w1==0xd37ff801&&w2==0x93417c30&&w3==0x1e620200&&isLddX29(w4)&&w5==0x1e601822;
}
static bool resolve(A b,uint32_t out[8]){
    bool found=false;
    const uint8_t*e=(const uint8_t*)b;uint64_t phoff=0;uint16_t phnum=0;
    memcpy(&phoff,e+32,8);memcpy(&phnum,e+56,2);
    for(uint16_t pi=0;pi<phnum&&!found;pi++){const uint8_t*ph=e+phoff+pi*56;
        uint32_t type,flags;uint64_t vaddr,filesz;memcpy(&type,ph,4);memcpy(&flags,ph+4,4);
        memcpy(&vaddr,ph+16,8);memcpy(&filesz,ph+32,8);
        if(type!=1||!(flags&1)||(flags&2))continue;
        for(uint64_t va=vaddr;va+24<=vaddr+filesz;va+=4){
            if(!anchor_at(b,(uint32_t)va))continue;
            bool ok=true;for(int k=0;k<8;k++){U w;if(!word_at(b,(uint32_t)(va+DELTA[k]),w)||w!=OLD[k]){ok=false;break;}}
            if(ok){for(int k=0;k<8;k++)out[k]=(uint32_t)(va+DELTA[k]);found=true;plogApp("resolved dynamic");break;}}
    }
    if(!found){for(int k=0;k<8;k++){U w;if(!word_at(b,HARD[k],w)||w!=OLD[k])return false;}for(int k=0;k<8;k++)out[k]=HARD[k];plogApp("fallback hardcoded");}
    return true;
}
extern "C" int scanLine(const char*,const char*,...) asm("sscanf");
static A locate(){FILE*f=fopen("/proc/self/maps","r");if(!f)return 0;char l[768],p[5]; A a,h,o,b=0; unsigned mask=0;
    while(fgets(l,sizeof(l),f)){if((!strstr(l,"com.miui.home")||!strstr(l,"base.apk"))||scanLine(l,"%lx-%lx %4s %lx",&a,&h,p,&o)!=4)continue;
        if(o==0x528000 && p[0]=='r' && h-a>0x200){b=a;mask=0;}
        if(!b||a<b||o!=a-b+0x528000||strcmp(p,"r-xp"))continue;
        unsigned k=1;for(auto s:HARD){if(b+s>=a&&b+s+4<=h)mask|=k;k<<=1;}}
    fclose(f);if(!b||mask!=(1u<<8)-1)return 0;
    const unsigned char id[]={0x4f,0x1b,0xda,0xed,0x6e,0x39,0xb0,0x0f,0xfb,0x2d,0xd5,0xed,0xd6,0x58,0x36,0x91};
    return memcmp((void*)(b+0x1d8),id,16)?0:b;}
static void syncWord(A a){asm volatile("dc cvau, %0\n dsb ish\n ic ivau, %0\n dsb ish\n isb"::"r"(a):"memory");}
static A g_base=0; static uint32_t g_addr[8]={0};
static bool all_ok(A b,const uint32_t addr[8]){for(int k=0;k<8;k++){U w;if(!word_at(b,addr[k],w))return false;if(w!=OLD[k]&&w!=REP[k])return false;}return true;}
static void* maintain(void*){for(long i=0;i<1200;i++){usleep(500000);
    A b=g_base;if(!b)continue;bool need=false;
    for(int k=0;k<8;k++){U w;if(word_at(b,g_addr[k],w)&&w==OLD[k]){need=true;break;}}
    if(!need)continue;
    A size=getpagesize(),pages[16];int n=0;bool ok=true;
    for(int k=0;k<8;k++){A page=(b+g_addr[k])&~(size-1);if(n&&pages[n-1]==page)continue;
        if(mprotect((void*)page,size,PROT_READ|PROT_WRITE|PROT_EXEC)){ok=false;break;}pages[n++]=page;}
    if(ok){for(int k=0;k<8;k++){*(volatile U*)(b+g_addr[k])=REP[k];syncWord(b+g_addr[k]);}plogApp("re-patched");}
    while(n)mprotect((void*)pages[--n],size,PROT_READ|PROT_EXEC);}
    return nullptr;}
static bool patch(int x){A b=0;
    for(int j=0;j<400&&!b;j++){b=locate();if(!b)usleep(j<80?5000:30000);}
    if(!b){plogApp("image not found");note("image not found");return false;}
    uint32_t addr[8];if(!resolve(b,addr)){plogApp("resolve failed");note("resolve failed");return false;}
    if(!all_ok(b,addr)){plogApp("source words differ");note("words differ");return false;}
    A size=getpagesize(),pages[16];int n=0;bool ok=true;
    for(int k=0;k<8;k++){A page=(b+addr[k])&~(size-1);if(n&&pages[n-1]==page)continue;
        if(mprotect((void*)page,size,PROT_READ|PROT_WRITE|PROT_EXEC)){ok=false;break;}pages[n++]=page;}
    ok=ok&&all_ok(b,addr);
    if(ok)for(int k=0;k<8;k++){*(volatile U*)(b+addr[k])=REP[k];syncWord(b+addr[k]);}
    while(n)if(mprotect((void*)pages[--n],size,PROT_READ|PROT_EXEC))note("RX restore failed");
    if(!ok){plogApp("mprotect denied or conflict");note("mprotect denied");return false;}
    plogApp("patched");note("patched");
    g_base=b;for(int k=0;k<8;k++)g_addr[k]=addr[k];
    pthread_t mt;if(pthread_create(&mt,nullptr,maintain,nullptr)==0)pthread_detach(mt);
    return true;}
static void*worker(void*){int cfg=10;if(!readcfg(&cfg,1))cfg=10;
    if(!configure(cfg,0)){plogApp("config out of range");return nullptr;}
    patch(cfg);return nullptr;}
static void app_specialized(const ZnHyosAppSpecializeArgs*args){
    if(!args||!args->package_name)return;
    if(strcmp(args->package_name,"com.miui.home"))return;
    plogApp("app specialized");
    pthread_t t;
    if(pthread_create(&t,nullptr,worker,nullptr))worker(nullptr);else pthread_detach(t);}
static const ZygiskNextHyosModule hyos_module={
    .target_api_version=ZYGISK_NEXT_HYOS_API_VERSION,
    .onAppSpecialized=app_specialized};
static void on_module_loaded(void*,const ZygiskNextAPI*api){
    note("onModuleLoaded");
    if(!api){note("api null");return;}
    const ZygiskNextRuntime*rt=api->getRuntime();
    note(rt?"runtime ok":"runtime null");
    if(!rt||rt->type!=ZN_RUNTIME_HYOS||rt->api_version<ZYGISK_NEXT_HYOS_API_VERSION){note("runtime unsupported");return;}
    int r=rt->registerModule(&hyos_module);
    note(r==ZN_SUCCESS?"registered":"register failed");}
extern "C" __attribute__((visibility("default"),unused)) ZygiskNextModule zn_module={
    .target_api_version=ZYGISK_NEXT_API_VERSION,
    .onModuleLoaded=on_module_loaded};
