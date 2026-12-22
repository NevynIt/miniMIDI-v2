"""Specialize the fixed R144 score. Keep Reed, sample transients and the final PCM clamp."""
from pathlib import Path
Path('build').mkdir(exist_ok=True)
src=Path('../r144/build/build-r119/labs/apc-emulator/performance/music.hpp').read_text()
def splice(start,end,replacement):
    global src
    i=src.index(start,src.index('void render(int16_t'))
    src=src[:i]+replacement+src[src.index(end,i):]

splice('    begin = seq.', '      for (auto &v : voice)', '''    for (int i=0;i<queued;i++) {
      auto &e=queue[i];
      if(e.port==from[direct+2] && e.event.offset==0) { e.event.origin=e.port; note(2,e.event); }
      else ++drops;
    }
    queued=0;
    // All events are on the block boundary. Dormant voices cannot wake mid-block.
    Voice *liveVoice[sizeof voice / sizeof voice[0]];
    int n=0;
    for (auto &v : voice)
      if (v.level || v.held || v.strike) liveVoice[n++]=&v;
    for(int f=0;f<count;f++,frames++) {
      int dry[8]{};
''')
splice("      for (auto &v : voice)", "        if (!v.level", """      for (int j=0;j<n;++j) {
        auto &v=*liveVoice[j];
""")
splice('        int ramp =', '        v.filter +=', """        int wave=r99::reed(v.phase, v.goal / 100, s.tone);
""")
splice('      for (int group =', '#ifdef APC_LIVE_SAMPLES','')
splice('      int bus[5]', '        // Keep headroom', '''      auto &s=song.strip[2];
      int x=dry[2]*s.volume/112;
      for(int ch=0;ch<2;ch++) {
        int y=x*(ch?s.pan:127-s.pan)/96;
''')
splice('    // Retire silent banks','\n  }\n};','')
Path('build/music.hpp').write_text(src)
