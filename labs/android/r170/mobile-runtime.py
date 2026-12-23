"""Generate Android-only adaptations without modifying pinned sources."""
from pathlib import Path
import shutil
base=Path('out/runtime')
shutil.copytree('deps/runtime',base,dirs_exist_ok=True)
shutil.copy('mobile.hpp',base)
import gm  # generate the pinned SF2 index
p=base/'player.hpp'
s=p.read_text().replace('#include "vendor/r159/rack.hpp"','#include "mobile.hpp"').replace('mm159::Rack<Voices, Pages> rack;', 'mm159::MobileRack rack;').replace('uint16_t waiting[2][128]{}, owner[2][128]{};', '''struct Hit {
    unsigned slot, key;
    bool held;
    mm161::Stream voice;
  };
  std::vector<Hit> hits;''')
p.write_text(s)
p=base/'player.cpp'
s=p.read_text()
s=s.replace('      memset(waiting[i], 0, sizeof waiting[i]);','''      hits.erase(std::remove_if(hits.begin(), hits.end(), [i](auto &h){return h.slot==unsigned(i);}),hits.end());''').replace('      memset(owner[i], 0, sizeof owner[i]);','')
s=s[:s.index('    auto &v = sample[i];')]+'''    if (e.status == 144 && e.b) {
      hits.push_back({unsigned(i),e.a,true,sample[i]});
      auto rc=hits.back().voice.note(e.a,e.b);
      if (rc!=mm161::Status::ok) {
        hits.pop_back();
        fail(mm161::reason(rc));
      }
    } else if (e.status==128 || e.status==144) {
      for(auto &h:hits)if(h.held && h.slot==unsigned(i) && h.key==e.a){
        h.held=false;
        h.voice.off(e.a);
        break;
      }
    } else if(e.status==176 && (e.a==120 || e.a==123)){
      hits.erase(std::remove_if(hits.begin(),hits.end(),[i](auto &h){return h.slot==unsigned(i);}),hits.end());
    }
'''+s[s.index('    return true;\n  }\n  // Program change'):]
s=s.replace('for (auto &s : sample)\n    if (s.ready() && s.active())','for (auto &h : hits)\n    if (auto &s=h.voice; s.ready() && s.active())')
s=s.replace('for (auto &v : sample)\n    if (v.active())','for (auto &h : hits)\n    if (auto &v=h.voice; v.active())')
s=s.replace('  rack.render(block, n);','''  hits.erase(std::remove_if(hits.begin(),hits.end(),[](auto &h){return !h.held&&!h.voice.active();}),hits.end());
  rack.render(block, n);''')
s=s.replace('  memset(waiting, 0, sizeof waiting);\n  memset(owner, 0, sizeof owner);','  hits.clear();')
s=s.replace('  if (host.event)','  rack.kit=set.song.kit;\n  if (host.event)')
p.write_text(s)
# The phone must accept the extra part at the MCU refusal checkpoint.
p=Path('deps/reference/replay.cpp')
s=p.read_text()
s=s[:s.index('      const auto *live = p.rack.applied(1);')]+'''      TEST(p.activate(3)==Status::ok && p.rack.applied(1) && p.rack.demand().voices);
      TEST(p.disable(3)==Status::ok);
'''+s[s.index('      p.clearError();',s.index('    case Refuse:')):]
Path('out/replay.cpp').write_text(s)
p=base/'player.cpp'
s=p.read_text().replace('      auto rc = s.service();','''      auto old=s.reads;
      auto rc = s.service();
      sample[h.slot].reads += s.reads-old;
      sample[h.slot].underruns += s.underruns;
      s.underruns=0;''')
p.write_text(s)
# SQP1 uses 16-bit row counts and 8-bit pass counts. Keep large buffers off
# Android's thread stacks and let the existing on-disk fields define capacity.
p=base/'vendor/r160/mini/sequencer.hpp'
p.write_text(p.read_text().replace('maxRows = 128, maxPasses = 16','maxRows = 65535, maxPasses = 255'))
p=base/'project.cpp'
s=p.read_text().replace('Byte bytes[studio::score_io::maxBytes];','''constexpr auto capacity=studio::score_io::maxBytes;
  std::vector<Byte> scratch(capacity);
  auto bytes=scratch.data();''').replace('sizeof bytes','capacity')
p.write_text(s)
p=Path('out/replay.cpp')
p.write_text(p.read_text().replace('p.rejected == 1 && p.good()', 'p.rejected == 0 && p.good()'))
# Keep performance queues proportional to actual overlap. The original arrays
# were sized for a small board. The counts still refer to the live prefix.
p=base/'vendor/r160/mini/sequencer.hpp'
s=p.read_text().replace('#include <cstddef>','#include <cstddef>\n#include <vector>').replace('queueSize = 32, maxVoices = 32','queueSize = INT32_MAX, maxVoices = INT32_MAX')
p.write_text(s)
p=base/'vendor/r160/mini/detail/state.hpp'
s=p.read_text().replace('Tail queue[queueSize];','std::vector<Tail> queue;').replace('Playing voices[maxVoices];','std::vector<Playing> voices;')
p.write_text(s)
p=base/'vendor/r160/src/editor.cpp'
p.write_text(p.read_text().replace('  new (&d) State{};', '  d.~State();\n  new (&d) State{};'))
p=base/'vendor/r160/src/player.cpp'
s=p.read_text().replace('  int index = d.queueCount++;','  if (d.queueCount == int(d.queue.size())) d.queue.emplace_back();\n  int index = d.queueCount++;').replace('        d.voices[d.voiceCount++]','        if (d.voiceCount == int(d.voices.size())) d.voices.emplace_back();\n        d.voices[d.voiceCount++]')
p.write_text(s)
# Follow automatic arrangement changes until the performer ends the take.
p=base/'vendor/r160/src/transport.cpp'
s=p.read_text().replace('  if (d.rec == tr && !d.freeTake) endTake();','''  if (d.rec == tr && !d.freeTake) {
    if (!inChain) endTake();
    else {
      d.recordSlot = slot;
      d.group = id();
      d.pass = 0;
      d.recLap = 0;
    }
  }''')
p.write_text(s)
p=base/'player.cpp'
p.write_text(p.read_text().replace('  rack.render(block, n);','''  for(unsigned i=0;i<8;i++){
    rack.attack[columns[i]]=set.song.strip[i].attack;
    rack.release[columns[i]]=set.song.strip[i].release;
  }
  rack.render(block, n);'''))
