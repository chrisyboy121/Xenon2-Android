// SPDX-License-Identifier: GPL-3.0-or-later
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/audioout.h>
#include <psp2/power.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <exception>
#include <pthread.h>
#include <sys/stat.h>
extern "C" {
unsigned int _newlib_heap_size_user=96*1024*1024;

}
int mobileMain(int,char**);
static const char* logName="ux0:/data/XN2VITA01/boot.txt";
void vitaLog(const char* stage){
 if(auto f=std::fopen(logName,"a")){
  std::fprintf(f,"%llu %s\n",(unsigned long long)sceKernelGetProcessTimeWide(),stage);
  std::fclose(f);
 }
}
static uint32_t* fb;
static int page,port=-1,aim=-1,fps,count;
static unsigned last;
static bool wide=false, turbo=true, stats=true, paused=false;
static uint64_t epoch;
static int width(){return wide?960:680;}
static int left(){return (960-width())/2;}
static int lut[960];
static void resize(){
 for(int x=0;x<width();++x)lut[x]=x*320/width();
}
static void show(uint32_t* p){
 SceDisplayFrameBuf frame{};
 frame.size=sizeof(frame);frame.base=p;frame.pitch=960;frame.width=960;frame.height=544;
 frame.pixelformat=SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
 sceDisplaySetFrameBuf(&frame,SCE_DISPLAY_SETBUF_NEXTFRAME);
 page=(page+1)%3;
}
static void box(uint32_t* p,int x,int y,int w,int h,uint32_t col){
 for(int j=0;j<h;++j)std::fill_n(p+(j+y)*960+x,w,col);
}
static void digits(uint32_t* p,int n){
 static const unsigned glyph[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,0x79a4,0x7be4,0x79cf};
 box(p,846,8,106,30,0xff201303);
 int seq[]={n/10%10,n%10,10,11,12};
 for(int k=0;k<5;k++)for(int j=0;j<15;j++)if(glyph[seq[k]]&(1<<(14-j)))
  box(p,854+k*18+(k>=2?6:0)+j%3*4,13+j/3*4,4,4,0xffc9fa66);
}
int androidTarget(){return aim;}
int androidInput(){
 do{
  SceCtrlData c{};sceCtrlPeekBufferPositive(0,&c,1);
  unsigned b=c.buttons,edge=b&~last;last=b;
  if(edge&SCE_CTRL_START){
   paused=!paused;aim=-1;epoch=0;
   if(paused){
    auto p=fb+page*960*544;
    auto src=fb+((page+2)%3)*960*544;
    for(int i=0;i<960*544;i++)p[i]=0xff000000|((src[i]>>1)&0x7f7f7f);
    for(int x:{450,490})box(p,x,234,20,76,0xffc9fa66);
    show(p);
   }
  }
  if(paused){sceKernelDelayThread(16000);continue;}
  if(edge&SCE_CTRL_SELECT){wide=!wide;resize();}
  if(edge&SCE_CTRL_TRIANGLE)stats=!stats;
  if(edge&SCE_CTRL_RTRIGGER)turbo=!turbo;
  int keys=0;
  if((b&SCE_CTRL_UP)||c.ly<80)keys|=1;
  if((b&SCE_CTRL_DOWN)||c.ly>176)keys|=2;
  if((b&SCE_CTRL_LEFT)||c.lx<80)keys|=4;
  if((b&SCE_CTRL_RIGHT)||c.lx>176)keys|=8;
  if(b&(SCE_CTRL_CROSS|SCE_CTRL_SQUARE))keys|=16;
  if(b&(SCE_CTRL_CIRCLE|SCE_CTRL_LTRIGGER))keys|=32;
  SceTouchData t{};aim=-1;
  if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&t,1)>0 && t.reportNum){
   int x=t.report[0].x/2-left(),y=t.report[0].y/2;
   aim=std::clamp(x*320/width(),0,319)|(std::clamp(y*256/544,0,255)<<9);
  }
  return keys|64|(85<<7)|(100<<14)|(1<<22)|(turbo?0:1<<23);
 }while(true);
}
bool androidFrame(const uint8_t* data,const int16_t* audio,int n){
 static unsigned ticks=0;
 if(!ticks)vitaLog("First video and audio buffers");
 if(++ticks==100)vitaLog("100 frames");
 if(ticks==500)vitaLog("500 frames");
 if(ticks==2000)vitaLog("2000 frames");
 static int16_t sound[2][1920] __attribute__((aligned(64)));
 static int filled=0,slot=0;
 if(port>=0){
  while(n>0){
   int k=std::min(n,1920-filled);
   memcpy(sound[slot]+filled,audio,2*k);audio+=k;n-=k;filled+=k;
   if(filled==1920){
    if(ticks==1)vitaLog("Submitting audio");
    if(sceAudioOutOutput(port,sound[slot])<0){vitaLog("Audio output failed");port=-1;}
    filled=0;slot^=1;
   }
  }
 }else sceKernelDelayThread(20000);
 auto now=sceKernelGetProcessTimeWide();
 if(!epoch){epoch=now;count=0;}
 if(now-epoch>=1000000){fps=int(count*1000000ULL/(now-epoch));epoch=now;count=0;}
 ++count;
 auto p=fb+page*960*544;
 int l=left(),w=width();
 if(l){box(p,0,0,l,544,0xff000000);box(p,960-l,0,l,544,0xff000000);}
 for(int y=0;y<544;y++){
  auto src=reinterpret_cast<const uint32_t*>(data)+(y*256/544)*320;
  auto row=p+960*y+l;
  for(int x=0;x<w;++x)row[x]=src[lut[x]];
 }
 if(stats)digits(p,std::min(fps,99));
 if(turbo)box(p,12,12,24,5,0xffc9fa66);
 show(p);if(ticks==1)vitaLog("First frame submitted");return true;
}
static int runPlayer(){
 vitaLog("Worker started");
 int id=sceKernelAllocMemBlock("X2Video",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,6*1024*1024,nullptr);
 void* ptr=nullptr;
 if(id<0||sceKernelGetMemBlockBase(id,&ptr)<0||!ptr){vitaLog("Display allocation failed");return 1;}
 fb=(uint32_t*)ptr;memset(fb,0,6*1024*1024);resize();
 box(fb,0,0,960,544,0xff211209);
 box(fb,320,268,320,8,0xff605030);box(fb,320,268,80,8,0xffc9fa66);
 show(fb);
 vitaLog("Display initialised");
 sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
 sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
 SceCtrlData c{};sceCtrlPeekBufferPositive(0,&c,1);
 bool quiet=(c.buttons&SCE_CTRL_LTRIGGER)!=0;
 if(!quiet)port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,960,48000,SCE_AUDIO_OUT_MODE_STEREO);
 vitaLog(quiet?"Silent test mode":(port>=0?"Audio port ready":"Audio unavailable"));
 std::string args[]={"x2","--headless","--assets","app0:/data/assets-cdtv","--game","cdtv","--music",quiet?"amiga":"cdtv","--frames","0","--report-every","0","--persist-dir","ux0:/data/XN2VITA01","--cdtv",quiet?"":"app0:/data/cdtv"};
 char* argv[18]={};int n=0;
 for(auto& a:args)argv[n++]=a.data();
 int result=99;
 try{result=mobileMain(n,argv);}catch(const std::exception& e){vitaLog(e.what());result=98;}catch(...){result=97;}
 char error[64];snprintf(error,sizeof(error),"Engine returned %d",result);vitaLog(error);
 if(port>=0)sceAudioOutReleasePort(port);
 if(result){box(fb,0,0,960,544,0xff251222);digits(fb,result);show(fb);sceKernelDelayThread(5000000);}
 return result;
}

static void* worker(void*){runPlayer();return nullptr;}
int main(){
 mkdir("ux0:/data/XN2VITA01",0777);
 if(FILE* f=fopen(logName,"w")){fputs("Xenon 2 Vita 0.2\n",f);fclose(f);}
 pthread_attr_t attr;
 if(pthread_attr_init(&attr)!=0){vitaLog("Thread init failed");return 1;}
 if(pthread_attr_setstacksize(&attr,4*1024*1024)!=0){vitaLog("Thread stack failed");return 1;}
 pthread_t thread;
 int rc=pthread_create(&thread,&attr,worker,nullptr);
 pthread_attr_destroy(&attr);
 if(rc){vitaLog("Worker creation failed");return 1;}
 pthread_join(thread,nullptr);
 return 0;
}
