// SPDX-License-Identifier: GPL-3.0-or-later
#include <vita2d.h>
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

#include <sys/stat.h>
extern "C" {
unsigned int _newlib_heap_size_user=96*1024*1024;

}
int mobileMain(int,char**);
static const char* logName="ux0:/data/XN2VITA01/boot.txt";
void vitaLog(const char* stage){
 if(auto f=std::fopen(logName,"a")){
  std::fputs(stage,f);std::fputc(10,f);
  std::fclose(f);
 }
}
static vita2d_texture* tex[3];
static int page,port=-1,aim=-1,fps,count;
static unsigned last;
static bool wide=false, turbo=true, stats=true, paused=false;
static uint64_t epoch;
static int width(){return wide?960:680;}
static int left(){return (960-width())/2;}
static void begin(){
 vita2d_start_drawing();
 vita2d_clear_screen();
}
static void show(){
 vita2d_end_drawing();
 vita2d_swap_buffers();
}
static void drawGame(){
 vita2d_draw_texture_scale(tex[page],float(left()),0.f,width()/320.f,544.f/256.f);
}
static void box(int x,int y,int w,int h,uint32_t col){
 vita2d_draw_rectangle(float(x),float(y),float(w),float(h),col);
}
static void digits(int n){
 static const unsigned glyph[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,0x79a4,0x7be4,0x79cf};
 box(846,8,106,30,0xff201303);
 int seq[]={n/10%10,n%10,10,11,12};
 for(int k=0;k<5;k++)for(int j=0;j<15;j++)if(glyph[seq[k]]&(1<<(14-j)))
  box(854+k*18+(k>=2?6:0)+j%3*4,13+j/3*4,4,4,0xffc9fa66);
}
int androidTarget(){return aim;}
int androidInput(){
 do{
  SceCtrlData c{};sceCtrlPeekBufferPositive(0,&c,1);
  unsigned b=c.buttons,edge=b&~last;last=b;
  if(edge&SCE_CTRL_START){
   paused=!paused;aim=-1;epoch=0;
   if(paused){
    begin();drawGame();
    box(0,0,960,544,0x88000000);
    for(int x:{450,490})box(x,234,20,76,0xffc9fa66);
    show();
   }
  }
  if(paused){sceKernelDelayThread(16000);continue;}
  if(edge&SCE_CTRL_SELECT){wide=!wide;}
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
 }else{
  static uint64_t due=0;
  uint64_t t=sceKernelGetProcessTimeWide();
  if(!epoch||due+40000<t)due=t;
  due+=20000;
  if(due>t)sceKernelDelayThread(unsigned(due-t));
 }
 auto now=sceKernelGetProcessTimeWide();
 if(!epoch){epoch=now;count=0;}
 if(now-epoch>=1000000){fps=int(count*1000000ULL/(now-epoch));epoch=now;count=0;}
 ++count;
 page=(page+1)%3;
 auto dst=vita2d_texture_get_datap(tex[page]);
 std::memcpy(dst,data,320*256*4);
 begin();drawGame();
 if(stats)digits(std::min(fps,99));
 if(turbo)box(12,12,24,5,0xffc9fa66);
 show();if(ticks==1)vitaLog("First frame submitted");return true;
}
static int runPlayer(){
 scePowerSetArmClockFrequency(444);
 vitaLog("Player started");
 vita2d_init();
 vita2d_set_vblank_wait(0);
 vita2d_set_clear_color(0xff080706);
 for(auto& t:tex){
  t=vita2d_create_empty_texture(320,256);
  if(!t||!vita2d_texture_get_datap(t)){vitaLog("Texture allocation failed");return 1;}
  vita2d_texture_set_filters(t,SCE_GXM_TEXTURE_FILTER_POINT,SCE_GXM_TEXTURE_FILTER_POINT);
  std::memset(vita2d_texture_get_datap(t),0,320*256*4);
 }
 begin();
 box(320,268,320,8,0xff605030);box(320,268,80,8,0xffc9fa66);
 show();
 vitaLog("Display initialised");
 sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
 sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
 SceCtrlData c{};sceCtrlPeekBufferPositive(0,&c,1);
 bool quiet=(c.buttons&SCE_CTRL_LTRIGGER)!=0;
 if(!quiet)port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,960,48000,SCE_AUDIO_OUT_MODE_STEREO);
 vitaLog(quiet?"Silent test mode":(port>=0?"Audio port ready":"Audio unavailable"));
 bool accurate=(c.buttons&SCE_CTRL_RTRIGGER)!=0;
 last=c.buttons;
 vitaLog(accurate?"Accurate timing":"Fast timing");
 std::string args[]={"x2","--headless","--assets","app0:/data/assets-cdtv","--game","cdtv","--music",quiet?"amiga":"cdtv","--frames","0","--report-every","0","--persist-dir","ux0:/data/XN2VITA01","--cdtv",quiet?"":"app0:/data/cdtv","--timing",accurate?"accurate":"fast"};
 char* argv[20]={};int n=0;
 for(auto& a:args)argv[n++]=a.data();
 int result=99;
 try{result=mobileMain(n,argv);}catch(const std::exception& e){vitaLog(e.what());result=98;}catch(...){result=97;}
 char error[64];snprintf(error,sizeof(error),"Engine returned %d",result);vitaLog(error);
 if(port>=0)sceAudioOutReleasePort(port);
 if(result){begin();digits(result);show();sceKernelDelayThread(5000000);}
 vita2d_wait_rendering_done();
 for(auto t:tex)vita2d_free_texture(t);
 vita2d_fini();
 return result;
}

int main(){
 mkdir("ux0:/data/XN2VITA01",0777);
 if(FILE* f=fopen(logName,"w")){fputs("Xenon 2 Vita 0.3\n",f);fclose(f);}
 return runPlayer();
}
