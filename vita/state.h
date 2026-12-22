// SPDX-License-Identifier: GPL-3.0-or-later
// Single local frame-boundary snapshot. Never persist pointers or host callbacks.
#include <type_traits>
#include <cstring>
extern size_t vitaCpuBytes(void**);
extern void vitaResult(int);
struct VitaSnapshot {
 std::vector<uint8_t> data;
 size_t at=0;
 bool loading=false;
 void block(void* ptr,size_t len){
  if(loading)std::memcpy(ptr,data.data()+at,len);
  else{auto p=static_cast<const uint8_t*>(ptr);data.insert(data.end(),p,p+len);}
  at+=len;
 }
 template<class... T> void fields(T&... x){
  static_assert((std::is_trivially_copyable_v<T> && ...));
  (block(&x,sizeof(x)),...);
 }
 static constexpr const char* path="ux0:/data/XN2VITA01/slot1.x2";
 static constexpr const char* backup="ux0:/data/XN2VITA01/slot1.bak";
 static constexpr const char* temp="ux0:/data/XN2VITA01/slot1.tmp";
 uint32_t checksum()const{
  uint32_t h=2166136261u;
  for(uint8_t b:data)h=(h^b)*16777619u;
  return h;
 }
 bool write(){
  FILE* f=std::fopen(temp,"wb");if(!f)return false;
  uint32_t h=checksum();
  bool ok=std::fwrite(data.data(),1,data.size(),f)==data.size()&&std::fwrite(&h,4,1,f)==1;
  if(std::fclose(f)||!ok){std::remove(temp);return false;}
  if(FILE* old=std::fopen(path,"rb")){
   std::fclose(old);std::remove(backup);
   if(std::rename(path,backup))return false;
  }
  if(std::rename(temp,path)){std::rename(backup,path);return false;}
  return true;
 }
 int read(){
  FILE* f=std::fopen(path,"rb");if(!f)f=std::fopen(backup,"rb");if(!f)return 3;
  uint32_t h=0;
  bool ok=std::fread(data.data(),1,data.size(),f)==data.size() && std::fread(&h,4,1,f)==1 && std::fgetc(f)==EOF;
  std::fclose(f);
  if(!ok||checksum()!=h)return 4;
  at=0;loading=true;return 0;
 }
 int run(bool load,x2::Machine& m,x2::Video& v,x2::cdtv::CdtvGame& game,x2::cdtv::CdtvMusic& music,
         uint64_t image,int& phase,uint16_t& ships){
  auto& files=game.files_;auto& p=m.paula;auto& cd=music.player_;
  if(!load&&(!files.open_.empty()||!music.pending_.empty()||!m.key_queue_.empty()))return 5;
  uint32_t version=0x58320501,mode=m.accurate()?1:0;
  int track=cd.track_;
  int64_t position=-1;
  for(auto& voice:cd.voices_)if(!voice.finished&&!voice.fading_out)position=voice.pos;
  data.reserve(m.chip.size()+8192);
  auto header=[&]{fields(version,image,mode,track,position);};
  auto body=[&]{
   void* cpu=nullptr;size_t bytes=vitaCpuBytes(&cpu);block(cpu,bytes);
   block(m.chip.data(),m.chip.size());
   fields(m.regs,m.dmacon,m.intena,m.intreq,m.adkcon,m.cia_a,m.cia_b,m.frame,m.display,
    m.line_cycles_,m.cpu_debt_,m.cia_eclock_acc_,m.irq_level_,m.cop_pc_,m.cop_waiting_,m.cop_stopped_,
    m.cop_skip_,m.cop_wait_ir1_,m.cop_wait_ir2_,m.cop_cur_insn_,m.blit_pending_,m.blit_zero_,
    m.line_start_abs_,m.line_base_,m.bus_cursor_,m.access_cck_,m.prev_pc_,m.prev_len_,
    m.dma_blank_,m.dma_display_,m.dma_dirty_,m.bpl_vstart_,m.bpl_vstop_,m.audio_dma_,m.audio_fetches_,
    m.dma_cop_,m.cop_dma_line_,m.cop_dma_next_,m.cop_write_cck_,m.bs_,m.blt_cck_,m.blt_start_cck_,
    m.blt_done_cck_,m.div_pending_,m.movem_extra_,m.exc_pending_,m.exc_prefetch_,m.in_exception_,
    m.joy0dat_,m.joy1dat_,m.fire1_,m.button2_,v.s_,v.frames_,phase,ships);
   fields(p.ch_,p.mir_,p.mir_owned_,p.fetches_,p.dma_,p.led_,p.now_,p.unit_left_,p.acc_l_,p.acc_r_,
    p.rc_l_,p.rc_r_,p.bq_l_,p.bq_r_,p.hp_xl_,p.hp_xr_,p.hp_yl_,p.hp_yr_,p.hist_pos_,p.phase_,p.frames_out_);
   block(p.hist_l_.data(),p.hist_l_.size()*sizeof(double));
   block(p.hist_r_.data(),p.hist_r_.size()*sizeof(double));
   fields(files.next_,game.handle_of_last_open_,game.stats_,music.wanted_,music.mixed_,music.game_volume_,
    music.last_,music.paused_,cd.volume_,cd.ticks_,cd.pause_gain_,cd.game_paused_);
  };
  header();body();
  if(!load)return write()?1:6;
  const auto id=image;
  int result=read();if(result)return result;
  header();
  if(version!=0x58320501||image!=id)return 4;
  if(mode!=unsigned(m.accurate()))return 7;
  auto source=music.disc_?music.disc_->track(track):nullptr;
  if(track && (!source||position < -1 || (position>=0 && uint64_t(position)>source->frames)))return 8;
  files.open_.clear();music.pending_.clear();v.events_.clear();m.key_queue_.clear();
  cd.voices_.clear();cd.stop();
  if(track){
   cd.play(source,track);
   if(position<0)cd.voices_.clear();
   else cd.voices_.back().pos=position;
  }
  body();
  p.out_.clear();m.line=0;
  return 2;
 }
};
