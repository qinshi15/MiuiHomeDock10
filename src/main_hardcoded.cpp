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
struct Site{U off,oldval,val;};
static Site sites[]={
 {0xc75f40,0x9a91a202,0xaa1103e2},
 {0xc75fd0,0x9a91a202,0xaa1103e2},
 {0xcb8148,0x9a91a201,0xaa1103e1},
 {0xb80460,0x5400084d,0x14000042},
 {0xb80b8c,0x5400076d,0x1400003b},
 {0xb81b44,0x5400066b,0x14000033},
 {0xc76468,0x540015e1,0x140000af},
 {0x96ad88,0x94000053,0xf85f03a0}};
static bool configure(int x,int y){(void)y;return x>=5&&x<=16;}
static bool match(A b){for(auto s:sites){U v=*(volatile U*)(b+s.off);if(v!=s.oldval&&v!=s.val)return false;}return true;}
extern "C" int scanLine(const char*,const char*,...) asm("sscanf");
static A locate(){FILE*f=fopen("/proc/self/maps","r");if(!f)return 0;char l[768],p[5]; A a,h,o,b=0; unsigned mask=0;
    while(fgets(l,sizeof(l),f)){if((!strstr(l,"com.miui.home")||!strstr(l,"base.apk"))||scanLine(l,"%lx-%lx %4s %lx",&a,&h,p,&o)!=4)continue;
        if(o==0x528000 && p[0]=='r' && h-a>0x200){b=a;mask=0;}
        if(!b||a<b||o!=a-b+0x528000||strcmp(p,"r-xp"))continue;
        unsigned k=1;for(auto s:sites){if(b+s.off>=a&&b+s.off+4<=h)mask|=k;k<<=1;}}
    fclose(f);if(!b||mask!=(1u<<(sizeof(sites)/sizeof(Site)))-1)return 0;
    const unsigned char id[]={0x4f,0x1b,0xda,0xed,0x6e,0x39,0xb0,0x0f,0xfb,0x2d,0xd5,0xed,0xd6,0x58,0x36,0x91};
    return memcmp((void*)(b+0x1d8),id,16)?0:b;}
static void syncWord(A a){asm volatile("dc cvau, %0\n dsb ish\n ic ivau, %0\n dsb ish\n isb"::"r"(a):"memory");}
static bool conflict(A b){for(auto s:sites){U v=*(volatile U*)(b+s.off);if(v!=s.oldval&&v!=s.val)return true;}return false;}
static A g_base=0;
static void* maintain(void*){for(long i=0;i<1200;i++){usleep(500000);
    A b=g_base;if(!b)continue;bool need=false;
    for(auto s:sites)if(*(volatile U*)(b+s.off)==s.oldval){need=true;break;}
    if(!need)continue;
    A size=getpagesize(),pages[16];int n=0;bool ok=true;
    for(auto s:sites){A page=(b+s.off)&~(size-1);if(n&&pages[n-1]==page)continue;
        if(mprotect((void*)page,size,PROT_READ|PROT_WRITE|PROT_EXEC)){ok=false;break;}pages[n++]=page;}
    if(ok){for(auto s:sites){*(volatile U*)(b+s.off)=s.val;syncWord(b+s.off);}plogApp("re-patched");}
    while(n)mprotect((void*)pages[--n],size,PROT_READ|PROT_EXEC);}
    return nullptr;}
static bool patch(int x){A b=0;
    for(int j=0;j<400&&!b;j++){b=locate();if(!b)usleep(j<80?5000:30000);}
    if(!b){plogApp("image not found");note("image not found");return false;}
    if(!match(b)){plogApp("source words differ");note("words differ");return false;}
    if(conflict(b)){plogApp("overlapping hook; skipped");note("overlap");return false;}
    A size=getpagesize(),pages[16];int n=0;bool ok=true;
    for(auto s:sites){A page=(b+s.off)&~(size-1);if(n&&pages[n-1]==page)continue;
        if(mprotect((void*)page,size,PROT_READ|PROT_WRITE|PROT_EXEC)){ok=false;break;}pages[n++]=page;}
    ok=ok&&match(b)&&!conflict(b);
    if(ok)for(auto s:sites){*(volatile U*)(b+s.off)=s.val;syncWord(b+s.off);}
    while(n)if(mprotect((void*)pages[--n],size,PROT_READ|PROT_EXEC))note("RX restore failed");
    if(!ok){plogApp("mprotect denied or conflict");note("mprotect denied");return false;}
    plogApp("patched");note("patched");
    g_base=b;pthread_t mt;if(pthread_create(&mt,nullptr,maintain,nullptr)==0)pthread_detach(mt);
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
