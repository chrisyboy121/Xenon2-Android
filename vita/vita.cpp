// SPDX-License-Identifier: GPL-3.0-or-later
#include <vita2d.h>
#include <psp2/display.h>
#include <atomic>
#include <pthread.h>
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
// The engine and presenter each own one slot. Exchange the third slot
// atomically so neither waits for the other's frame or scans a partial image.
struct alignas(64) Picture {
 uint8_t rgba[320*256*4];
 uint64_t when;
};
static Picture images[3];
static std::atomic<int> middle{1}, ready{0}, view{0}, fps{0};
static std::atomic<bool> quit{false},paused{false},stats{true},turbo{true},blend{true};
static unsigned last;
static int port=-1,aim=-1,count;
static uint64_t epoch;
static vita2d_texture* tex[4];
struct View {int left,width,top,height;};
static constexpr View views[]={{45,870,14,200},{0,960,14,200},{140,680,0,256}};
static constexpr char settings[]="ux0:/data/XN2VITA01/screen.bin";
static void saveView(){
 if(auto f=fopen(settings,"wb")){
  fputc(view.load(),f);fputc(blend.load(),f);fclose(f);
 }
}
static void begin(){
 vita2d_start_drawing();
 vita2d_clear_screen();
}
static void show(){
 vita2d_end_drawing();
 vita2d_swap_buffers();
}
static void layer(int slot,const View& v,int opacity){
 vita2d_draw_texture_tint_part_scale(tex[slot],float(v.left),0,0,float(v.top),320,float(v.height),
   v.width/320.f,544.f/v.height,0xffffffu|(unsigned(opacity)<<24));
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
static void* displayLoop(void*){
 vita2d_init();
 vita2d_set_vblank_wait(0);
 vita2d_set_clear_color(0xff000000);
 for(auto& t:tex){
  t=vita2d_create_empty_texture(320,256);
  if(!t || !vita2d_texture_get_datap(t)){ready=-1;return nullptr;}
  vita2d_texture_set_filters(t,SCE_GXM_TEXTURE_FILTER_POINT,SCE_GXM_TEXTURE_FILTER_POINT);
 }
 begin();box(320,268,320,8,0xff605030);box(320,268,80,8,0xffc9fa66);show();
 ready=1;
 int readSlot=2,page=0,received=0;
 uint64_t stamp=0,period=20000;
 while(!quit){
  sceDisplayWaitVblankStart();
  if(middle.load()&4){
   readSlot=middle.exchange(readSlot)&3;
   const Picture& picture=images[readSlot];
   page=(page+1)%4;
   memcpy(vita2d_texture_get_datap(tex[page]),picture.rgba,sizeof(picture.rgba));
   period=std::clamp<uint64_t>(picture.when-stamp,16000,33000);
   stamp=picture.when;
   if(received<2)++received;
  }
  if(!received)continue;
  const auto v=views[view.load()];
  const uint64_t age=sceKernelGetProcessTimeWide()-stamp;
  begin();
  if(blend && received>1 && age<period && !paused){
   layer((page+3)%4,v,255);
   layer(page,v,int(255*age/period));
  }else layer(page,v,255);
  if(stats)digits(std::min(fps.load(),99));
  if(turbo)box(12,12,24,5,0xffc9fa66);
  if(paused){
   box(0,0,960,544,0x88000000);
   for(int x:{450,490})box(x,234,20,76,0xffc9fa66);
  }
  show();
 }
 vita2d_wait_rendering_done();
 for(auto t:tex)vita2d_free_texture(t);
 vita2d_fini();
 return nullptr;
}
int androidTarget(){return aim;}
int androidInput(){
 do{
  SceCtrlData c{};sceCtrlPeekBufferPositive(0,&c,1);
  unsigned b=c.buttons,edge=b&~last;last=b;
  if(edge&SCE_CTRL_START){
   paused=!paused;aim=-1;epoch=0;
  }
  if(edge&SCE_CTRL_SELECT){view=(view.load()+1)%3;saveView();}
  if(edge&SCE_CTRL_SQUARE){blend=!blend;saveView();}
  if(paused){sceKernelDelayThread(16000);continue;}
  if(edge&SCE_CTRL_TRIANGLE)stats=!stats;
  if(edge&SCE_CTRL_RTRIGGER)turbo=!turbo;
  int keys=0;
  if((b&SCE_CTRL_UP)||c.ly<80)keys|=1;
  if((b&SCE_CTRL_DOWN)||c.ly>176)keys|=2;
  if((b&SCE_CTRL_LEFT)||c.lx<80)keys|=4;
  if((b&SCE_CTRL_RIGHT)||c.lx>176)keys|=8;
  if(b&SCE_CTRL_CROSS)keys|=16;
  if(b&(SCE_CTRL_CIRCLE|SCE_CTRL_LTRIGGER))keys|=32;
  SceTouchData t{};aim=-1;
  if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&t,1)>0 && t.reportNum){
   auto v=views[view.load()];
   int x=t.report[0].x/2-v.left,y=t.report[0].y/2;
   aim=std::clamp(x*320/v.width,0,319)|(std::clamp(v.top+y*v.height/544,0,255)<<9);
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
 if(now-epoch>=1000000){fps=int((count*1000000ULL+(now-epoch)/2)/(now-epoch));epoch=now;count=0;}
 ++count;
 static int writeSlot=0;
 auto& frame=images[writeSlot];
 memcpy(frame.rgba,data,sizeof(frame.rgba));
 frame.when=sceKernelGetProcessTimeWide();
 writeSlot=middle.exchange(writeSlot|4)&3;
 if(ticks==1)vitaLog("First frame submitted");
 return true;
}
static int runPlayer(){
 scePowerSetArmClockFrequency(444);
 vitaLog("Player started");
 if(auto f=fopen(settings,"rb")){
  int vi=fgetc(f),bl=fgetc(f);fclose(f);
  if(vi>=0 && vi<3)view=vi;
  if(bl==0||bl==1)blend=bl!=0;
 }
 pthread_t thread;
 pthread_attr_t attr;
 pthread_attr_init(&attr);
 pthread_attr_setstacksize(&attr,1024*1024);
 int rc=pthread_create(&thread,&attr,displayLoop,nullptr);
 pthread_attr_destroy(&attr);
 if(rc){vitaLog("Presenter thread failed");return 1;}
 while(!ready)sceKernelDelayThread(1000);
 if(ready<0){pthread_join(thread,nullptr);vitaLog("GPU setup failed");return 1;}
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
 quit=true;
 pthread_join(thread,nullptr);
 return result;
}

int main(){
 mkdir("ux0:/data/XN2VITA01",0777);
 if(FILE* f=fopen(logName,"w")){fputs("Xenon 2 Vita 0.4\n",f);fclose(f);}
 return runPlayer();
}
