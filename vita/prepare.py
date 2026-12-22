from pathlib import Path
m=Path('runtime/main.cpp')
s=m.read_text().replace('__ANDROID__','X2_VITA').replace('opt.present.interp=true;', 'opt.present.interp=false;')
a=s.index('        // One picture every')
b=s.index('        m.paula.output().clear();',a)
s=s[:a]+'''        if(!androidFrame(video.front().data(),m.paula.output().data(),int(m.paula.output().size())))break;
'''+s[b:]
m.write_text(s)
# Keep 44.1 kHz stereo and the original loop lengths while streaming compressed tracks.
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
