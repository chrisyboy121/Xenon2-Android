from pathlib import Path
m=Path('runtime/main.cpp')
s=m.read_text().replace('__ANDROID__','X2_VITA').replace('opt.present.interp=true;', 'opt.present.interp=false;')
a=s.index('        // One picture every')
b=s.index('        m.paula.output().clear();',a)
s=s[:a]+'''        if(!androidFrame(video.front().data(),m.paula.output().data(),int(m.paula.output().size())))break;
'''+s[b:]
m.write_text(s)
# Use preconverted 48 kHz stereo and original loop durations while streaming compressed tracks.
p=Path('vendor/audio/stb_vorbis_impl.c')
p.write_text(p.read_text().replace('#define STB_VORBIS_NO_STDIO',''))
p=Path('runtime/cdtv/cdtv_disc.cpp')
p.write_text(p.read_text().replace('size / 4 != t.frames','(file.ends_with(".ogg") ? size<64 : size / 4 != t.frames)'))
p=Path('runtime/cdtv/cd_player.cpp')
s=p.read_text().replace('#include <cmath>', '''#include <cmath>
#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_INTEGER_CONVERSION
#include "stb_vorbis.c"''')
s=s.replace('class CdTrackStream final', '''class VitaTrack final : public audio::StreamSource {
    stb_vorbis* decoder;
    int64_t start=0, end=0;
    float cache[4096*2];
public:
    explicit VitaTrack(const TrackSource& t) : decoder(stb_vorbis_open_filename(t.path.c_str(),nullptr,nullptr)) {}
    ~VitaTrack(){ if(decoder)stb_vorbis_close(decoder); }
    void read(int64_t first,size_t n,float* out) override {
        std::fill_n(out,n*2,0.f);
        while(n && first<0){++first;--n;out+=2;}
        while(n && decoder){
            if(first<start || first>=end){
                if(first!=end && !stb_vorbis_seek(decoder,unsigned(first)))return;
                start=first;
                end=start+stb_vorbis_get_samples_float_interleaved(decoder,2,cache,8192);
                if(end==start)return;
            }
            size_t k=std::min(n,size_t(end-first));
            for(size_t j=0;j<k*2;++j)*out++=cache[(first-start)*2+j]*32768.f;
            n-=k;first+=k;
        }
    }
};
class CdTrackStream final''').replace('s->open = [copy]()','if(t.path.ends_with(".ogg"))s->open=[copy](){return std::make_unique<VitaTrack>(copy);};\n    else s->open = [copy]()')
p.write_text(s)
s=m.read_text().replace('extern int androidInput();','extern void vitaLog(const char*);\nextern int androidInput();')
for marker,label in [
 ('    x2::pack::set_audio_codec(', 'Engine entry'),
 ('    x2::GameAssets assets;', 'Opening game files'),
 ('    x2::Machine m((', 'Initialising machine'),
 ('    const x2::BuildInfo& build = *assets.build;', 'Starting game CPU'),
 ('    x2::Video video;', 'Initialising video'),
 ('    m.paula.configure(opt.audio);', 'Initialising sound'),
 ('        cdtv = std::make_unique<x2::cdtv::CdtvMusic>();', 'Opening soundtrack'),
 ('                cdtv->set_disc(&cd_disc);', 'Soundtrack ready'),
 ('    int lastMix=-1, turboPhase=0;', 'Entering game loop')]:
 assert s.count(marker)>=1,marker
 s=s.replace(marker,'    vitaLog("'+label+'");\n'+marker,1)
s=s.replace('        m.run_frame();','        if(!f)vitaLog("First CPU frame");\n        m.run_frame();')
m.write_text(s)
# The Vita formatter consumed the file count as a string address after %zu.
# Keep the console-only reports out of the Vita executable.
s=m.read_text()
for prefix,log in [('cdtv: %zu CD tracks','Disc audio indexed'),('CDTV release: %zu disc files','Disc files ready')]:
 a=s.index('std::printf("'+prefix)
 b=s.index(';',a)+1
 s=s[:a]+'vitaLog("'+log+'");'+s[b:]
s=s.replace('std::printf(', 'vitaConsole(')
m.write_text('static inline int vitaConsole(const char*, ...){return 0;}\n'+s)

# Decode eight low-resolution pixels at a time. Keep the original path for
# high resolution, HAM, mid-line register writes and active sprite spans.
p=Path('runtime/gfx/video.cpp')
s=p.read_text()
s=s.replace('    pf_.fill(0);','''    alignas(8) uint8_t lo[kHiresSpan/2+16]={};
    static constexpr auto expand=[]{
        std::array<uint64_t,256> table{};
        for(unsigned i=0;i<256;i++)for(int j=0;j<8;j++)
            table[i]|=uint64_t((i>>(7-j))&1)<<(8*j);
        return table;
    }();
    if(hires)pf_.fill(0);''')
s=s.replace('                for (int b = 0; b < 16; ++b) {','''                if(!hires){
                    int pos=base/2;
                    if(pos<kHiresSpan/2){
                        uint64_t a,b;
                        std::memcpy(&a,lo+pos,8);std::memcpy(&b,lo+pos+8,8);
                        a|=expand[d>>8]<<p;b|=expand[d&255]<<p;
                        std::memcpy(lo+pos,&a,8);std::memcpy(lo+pos+8,&b,8);
                    }
                    continue;
                }
                for (int b = 0; b < 16; ++b) {''')
s=s.replace('int idx = pf_[size_t(2 * x + k)];','int idx = hires ? pf_[size_t(2 * x + k)] : lo[x];')
s=s.replace('        bool pal_taken = !idx_out;', '''        while(ev<events_.size() && events_[ev].hpos*2<=kFbLeft)apply(events_[ev++]);
        bool simple=!idx_out && !hires && !(s_.bplcon0&0x0800)
          && (ev==events_.size() || events_[ev].hpos*2>=kFbLeft+kFbWidth);
        int sx0=kFbWidth,sx1=0;
        if(simple){
            for(const Sprite& sp:s_.spr)if(sp.armed && (sp.data|sp.datb)){
                int x=sp.hstart()+1-kFbLeft;
                sx0=std::min(sx0,x);sx1=std::max(sx1,x+16);
            }
            uint32_t palette[64];
            for(int i=0;i<32;++i)palette[i]=rgba_of(s_.color[i]);
            if(s_.bplcon0&0x400){
                int p1=s_.bplcon2&7,p2=(s_.bplcon2>>3)&7;
                bool pri=p2<p1 || (p2==p1 && (s_.bplcon2&0x40));
                uint32_t orig[16];std::memcpy(orig,palette,sizeof(orig));
                for(int i=0;i<64;i++){
                    int a=(i&1)|((i>>1)&2)|((i>>2)&4);
                    int b=((i>>1)&1)|((i>>2)&2)|((i>>3)&4);
                    palette[i]=orig[b && (!a || pri) ? b+8 : a];
                }
            }else if(planes>5){
                for(int i=32;i<64;++i)palette[i]=rgba_of(half_bright(s_.color[i-32]));
            }
            const int x0=std::clamp((s_.diwstrt&255)-kFbLeft,0,kFbWidth);
            const int x1=vwin?std::clamp(((s_.diwstop&255)|256)-kFbLeft,x0,kFbWidth):x0;
            for(int x=0;x<x0;x++)std::memcpy(out+4*x,palette,4);
            for(int x=x0;x<x1;x++)std::memcpy(out+4*x,palette+lo[x+kFbLeft],4);
            for(int x=x1;x<kFbWidth;x++)std::memcpy(out+4*x,palette,4);
            // Only the intervals containing sprites require priority tests.
            sx0=std::max(sx0,x0);sx1=std::min(sx1,x1);
        }else {sx0=0;sx1=kFbWidth;}
        bool pal_taken = !idx_out;''')
s=s.replace('for (int X = 0; X < kFbWidth; ++X)', 'for (int X = sx0; X < sx1; ++X)')
s=s.replace('            uint16_t c[2];','''            if(!hires && !(s_.bplcon0&0xc00) && !idx_out){
                bool spr=false;
                for(const auto& sp:s_.spr)if(sp.armed && (sp.data|sp.datb) && unsigned(x-sp.hstart()-1)<16){spr=true;break;}
                if(!spr){
                    int i=vwin && x>=hstart && x<hstop ? lo[x] : 0;
                    auto pixel=rgba_of(i>=32?half_bright(s_.color[i&31]):s_.color[i]);
                    std::memcpy(out+4*X,&pixel,4);continue;
                }
            }
            uint16_t c[2];''')
p.write_text(s)
# Avoid collecting PC histograms for the desktop profiler on each scanline.
p=Path('runtime/machine.cpp')
p.write_text(p.read_text().replace('        ++pc_samples[pc()];',''))

# VPK music is already resampled offline, so the CD player can use direct reads.
p=Path('runtime/cdtv/cd_player.cpp')
p.write_text(p.read_text().replace('s->rate = kSampleRate;', 's->rate = t.path.ends_with(".ogg") ? 48000 : kSampleRate;'))
# At 2x oversampling the 63-tap filter has the same duration as 127 taps at 4x.
# Symmetry allows one multiply per pair of coefficients.
p=Path('runtime/audio/paula.cpp')
s=p.read_text().replace('kOversample = 4','kOversample = 2').replace('kFirTaps = 127','kFirTaps = 63')
a=s.index('    size_t n = fir_.size(), p = hist_pos_;')
b=s.index('    auto to_i16',a)
s=s[:a]+'''    unsigned p=hist_pos_,q=p==0?kFirTaps-1:p-1;
    for(int i=0;i<kFirTaps/2;++i){
        sl+=fir_[i]*(hist_l_[p]+hist_l_[q]);
        sr+=fir_[i]*(hist_r_[p]+hist_r_[q]);
        if(++p==kFirTaps)p=0;
        q=q==0?kFirTaps-1:q-1;
    }
    sl+=fir_[kFirTaps/2]*hist_l_[p];
    sr+=fir_[kFirTaps/2]*hist_r_[p];
''' +s[b:]
p.write_text(s)
# Fast mode has no per-access bus waits or trace output. Inline chip RAM fetches.
p=Path('runtime/machine.cpp')
s=p.read_text().replace('    bool timed = m->accurate() && !x2_fetch(a, 2);','''    if(!m->accurate() && (a&0xffffff)<0x200000 && !m->bus_log){
        auto ptr=m->chip.data();
        return (unsigned(ptr[a&m->chip_mask])<<8)|ptr[(a+1)&m->chip_mask];
    }
    bool timed = m->accurate() && !x2_fetch(a, 2);''')
p.write_text(s)

# The snapshot helper has narrow access to the emulator's internal registers.
for header in ['machine.h','audio/paula.h','gfx/video.h','cdtv/cdtv_game.h','cdtv/cdtv_music.h','cdtv/cd_player.h']:
 p=Path('runtime')/header
 p.write_text('struct VitaSnapshot;\n'+p.read_text().replace('private:', 'private:\n    friend struct ::VitaSnapshot;'))
p=Path('runtime/machine.cpp')
p.write_text(p.read_text()+'''
#include <cstddef>
size_t vitaCpuBytes(void** out){
 *out=&m68ki_cpu.dar[0];
 return offsetof(m68ki_cpu_core,address_mask)-offsetof(m68ki_cpu_core,dar);
}
''')
s=m.read_text().replace('extern void vitaLog(const char*);',Path(__file__).with_name('state.h').read_text()+'\nextern void vitaLog(const char*);')
s=s.replace('        if(buttons<0)break;', '''        while(buttons>=0 && (buttons & (3<<24))){
            int result=VitaSnapshot{}.run((buttons&(1<<25))!=0,m,video,cdtv_game,*cdtv,image_hash,turboPhase,last_ships);
            if(result==2){f=m.frame;lastMix=-1;}
            vitaResult(result);
            buttons=androidInput();
        }
        if(buttons<0)break;''')
s=s.replace('if(turboPhase>=3)buttons&=~16;', '''int half=3+3*((buttons>>26)&3);
            if(turboPhase>=half)buttons&=~16;''').replace('(turboPhase+1)%6','(turboPhase+1)%(2*half)')
m.write_text(s)
