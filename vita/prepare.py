from pathlib import Path
m=Path('runtime/main.cpp')
s=m.read_text().replace('__ANDROID__','X2_VITA').replace('opt.present.interp=true;', 'opt.present.interp=false;')
a=s.index('        // One picture every')
b=s.index('        m.paula.output().clear();',a)
s=s[:a]+'''        if(!androidFrame(video.front().data(),m.paula.output().data(),int(m.paula.output().size())))break;
'''+s[b:]
m.write_text(s)
