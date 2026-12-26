#pragma once
// Android adapter for the R159 rack. Keep the patch format and DSP kernels.
// Allocation follows live notes and sounding patch generations, not MCU pages.
#include "vendor/r159/rack.hpp"
#include <cmath>
#include <vector>

namespace mm159 {
#include "gm.hpp"
inline std::vector<short> gmPcm;
inline int programGM(const Patch &p) {
  auto tag=p.voice.literal[0];
  return p.voice.kind==FM2 && !memcmp(tag,"TGM",3) && uint8_t(tag[3])<136
      ? int(uint8_t(tag[3])) : -1;
}
inline std::vector<short> bank[72];
// Device mix survives rack and project replacement. Zero attenuation is unity.
inline int attenuation[64]{};
inline int pocket(const Patch &p) {
  auto tag = p.voice.literal[0];
  return p.voice.kind == FM2 && !memcmp(tag, "PKT", 3) && tag[3] < 8 ? tag[3]
                                                                     : -1;
}
inline Patch instrument(int index) {
  auto p = *stock(Sound::Tines);
  memcpy(p.voice.literal[0], "PKT", 3);
  p.voice.literal[0][3] = index;
  return p;
}
class MobileRack {
  struct Note {
    State dsp{};
    unsigned key, velocity, env = 0, age = 0;
    uint64_t serial;
    bool down = true, released = false;
    int sample = -1;
    double pos = 0, increment = 1;
    int filtered = 0;
    const Zone *zone = nullptr;
    double level=0, gain=1, decay=1, sustain=1, fade=1;
    bool kitNote=false;
    bool soundfont(int64_t &mix) {
      auto &z=*zone;
      if ((z.mode==1 || (z.mode==3 && !released)) && pos>=z.until)
        pos=z.loop+std::fmod(pos-z.loop,z.until-z.loop);
      if (pos>=z.end) return true;
      int i=int(pos);
      double x=gmPcm[i];
      if (i+1<z.end) x+=(gmPcm[i+1]-x)*(pos-i);
      pos+=increment;
      if (released && !kitNote) {
        level*=fade;
        if(level<0.0001)return true;
      } else if(age<unsigned(z.attack)) level=double(age+1)/z.attack;
      else if(age>=unsigned(z.attack+z.hold)) level=std::max(sustain,level*decay);
      ++age;
      mix+=int(x*gain*level);
      return false;
    }
  };
  struct Page {
    Patch patch;
    unsigned slot, tail = 0;
    bool current = true;
    State fx[2]{};
    std::vector<Note> notes;
  };
  std::vector<Page> pages;
  uint64_t now = 0, serial = 0;
  bool pedal[17]{};
  unsigned volume[17]{};
  Page *current(unsigned s) {
    for (auto &p : pages)
      if (p.current && p.slot == s)
        return &p;
    return nullptr;
  }
  static Sample clip(int64_t v) {
    return std::clamp<int64_t>(v, -32768, 32767);
  }
  void reclaim() {
    pages.erase(std::remove_if(pages.begin(), pages.end(),
                               [](auto &p) {
                                 return !p.current && !p.tail &&
                                        p.notes.empty();
                               }),
                pages.end());
  }

public:
  unsigned kit = 0;
  unsigned attack[17]{}, release[17]{};
  MobileRack() {
    std::fill_n(volume, 17, 110);
    load(1, *stock(Sound::Tines));
  }
  uint64_t frame() const { return now; }
  const Patch *applied(unsigned s) const {
    for (auto &p : pages)
      if (p.current && p.slot == s)
        return &p.patch;
    return nullptr;
  }
  Demand demand() const {
    Demand d{sizeof(*this), sizeof(Page), sizeof(Note)};
    for (auto &p : pages) {
      d.pages += p.current;
      d.draining += !p.current;
      d.voices += p.notes.size();
      if (p.patch.voice.kind == VM)
        d.vmVoices += p.notes.size();
    }
    return d;
  }
  // Old projects retain their device-specific reservation hints for export.
  Status configure(unsigned s, unsigned low, unsigned high) {
    return s && s <= 16 && high && low <= high ? Status::ok : Status::invalid;
  }
  Status select(unsigned s, const Patch &patch, Mode mode) {
    if (!s || s > 16)
      return Status::invalid;
    auto result = validate(patch);
    if (result != Status::ok)
      return result;
    Patch copy = patch;
    if (mode == Mode::single)
      for (unsigned i = 1; i <= 16; i++)
        if (i != s)
          disable(i);
    if (auto p = current(s))
      p->current = false;
    reclaim();
    pages.push_back({copy, s});
    return Status::ok;
  }
  Status load(unsigned s, const Patch &patch) {
    return select(s, patch, Mode::multi);
  }
  void releaseSlot(unsigned s, bool cut = false) {
    if (!s || s > 16)
      return;
    pedal[s] = false;
    for (auto &p : pages)
      if (p.slot == s) {
        if (cut) {
          p.notes.clear();
          p.tail = 0;
          p.fx[0] = {};
          p.fx[1] = {};
        } else
          for (auto &n : p.notes) {
            n.down = false;
            n.released = true;
          }
      }
    reclaim();
  }
  void disable(unsigned s) {
    if (auto p = current(s))
      p->current = false;
    releaseSlot(s, true);
  }
  void panic() {
    for (unsigned i = 1; i <= 16; i++)
      releaseSlot(i, true);
  }
  Status send(Event e) {
    unsigned s = e.slot, a = e.a, b = e.b, type = e.status & 240;
    if (!s || s > 16 || a > 127 || b > 127)
      return Status::invalid;
    if (e.frame != now)
      return Status::time;
    if (type == 128 || (type == 144 && !b)) {
      Note *old = nullptr;
      for (auto &p : pages)
        if (p.slot == s)
          for (auto &n : p.notes)
            if (n.down && n.key == a && (!old || old->serial > n.serial))
              old = &n;
      if (old) {
        // Each layer of one SF2 attack shares its serial.
        for(auto &p:pages) if(p.slot==s)
          for(auto &n:p.notes) if(n.serial==old->serial){
            n.down=false;
            n.released=!pedal[s];
          }
      }
      return Status::ok;
    }
    Page *page = current(s);
    if (!page)
      return Status::disabled;
    auto &p = page->patch;
    if (type == 144) {
      Note n{};
      n.key = a;
      n.velocity = b;
      n.serial = ++serial;
      int gm=programGM(p);
      if(gm>=0 && !gmPcm.empty()){
        for(int j=firstZone[gm];j<firstZone[gm+1];++j){
          auto &z=zones[j];
          if(int(a)<z.low || int(a)>z.high)continue;
          n.zone=&z;
          n.pos=z.start;
          n.kitNote=gm>=128 && !z.mode;
          n.increment=z.rate/48000.0*std::exp2(((int(a)-z.root)*z.scale+z.tune)/1200.0);
          n.gain=b/160.0*std::pow(10.,-z.loss/200.);
          n.sustain=std::pow(10.,-z.sustain/200.);
          n.decay=std::pow(1.e-5,1.0/z.decay);
          n.fade=std::pow(1.e-5,1.0/z.release);
          page->notes.push_back(n);
        }
        return Status::ok;
      }
      int timbre = pocket(p);
      if (p.voice.kind == Drum && !bank[0].empty()) {
        // Preserve the familiar MIDI kick, snare and closed hat keys.
        unsigned i = (a + 64 - 36) % 64;
        if (i == 2)
          i = 1;
        else if (i == 1)
          i = 6;
        else if (i == 6)
          i = 2;
        n.sample = (i + kit * 8) % 64;
      } else if (timbre >= 0 && !bank[64 + timbre].empty()) {
        n.sample = 64 + timbre;
        n.increment = std::exp2((int(a) - 60) / 12.0);
      } else
        detail::attack(n.dsp, p.voice, a);
      page->notes.push_back(n);
      return Status::ok;
    }
    if (type != 176)
      return Status::unsupported;
    if (a == 120 || a == 123)
      releaseSlot(s, a == 120);
    else if (a == 64) {
      pedal[s] = b >= 64;
      if (!pedal[s])
        for (auto &q : pages)
          if (q.slot == s)
            for (auto &n : q.notes)
              if (!n.down)
                n.released = true;
    } else if (a == 7)
      volume[s] = b;
    else if (a == 74)
      p.colour = b;
    else if (a == 10)
      p.pan = b;
    else if (a == 71)
      p.amount[0] = b;
    else if (a == 72)
      p.amount[1] = b;
    else
      return Status::unsupported;
    return Status::ok;
  }
  void render(Sample *lr, unsigned frames) {
    for (unsigned frame = 0; frame < frames; frame++) {
      int64_t left = 0, right = 0;
      for (auto &page : pages) {
        if (page.notes.empty() && !page.tail)
          continue;
        int64_t mix = 0;
        auto &p = page.patch;
        auto end =
            std::remove_if(page.notes.begin(), page.notes.end(), [&](Note &n) {
              if(n.zone)return n.soundfont(mix);
              int tone;
              if (n.sample >= 0) {
                auto &pcm = bank[n.sample];
                // Loop a steady portion of the Pocket sustain with a crossfade.
                // Drums and the decaying Glass sample remain one-shots.
                bool loop =
                    n.sample >= 64 && n.sample < 71 && pcm.size() > 144001;
                if (loop && n.pos >= 144000)
                  n.pos -= 91200;
                size_t i = n.pos;
                if (i >= pcm.size())
                  return true;
                tone = pcm[i];
                if (i + 1 < pcm.size())
                  tone += int((pcm[i + 1] - tone) * (n.pos - i));
                if (loop && i >= 139200) {
                  double fade = (n.pos - 139200) / 4800;
                  tone = int(tone * (1 - fade) + pcm[i - 91200] * fade);
                }
                if (n.sample < 64)
                  {
                    // Match trims to the displayed MIDI pad order.
                    constexpr int pad[]={0,2,6,3,4,5,1,7};
                    tone=tone*(100-attenuation[(n.sample&~7)+pad[n.sample%8]])/100;
                  }
                n.pos += n.increment;
                if (n.sample >= 64) {
                  n.filtered += (tone - n.filtered) * (p.colour + 1) / 128;
                  tone = n.filtered;
                }
                if (n.sample < 64)
                  n.env = 4096;
              } else
                tone = detail::synth(n.dsp, p.voice, p.colour);
              bool drum = p.voice.kind == Drum;
              if ((!drum && n.released) ||
                  (drum && n.sample < 0 && n.age++ >= 64)) {
                unsigned step = drum && n.dsp.r[7] == 2 ? 2 : 1;
                if (n.sample >= 64)
                  step = 1 + 32 / (1 + release[page.slot]);
                if (n.env <= step)
                  return true;
                n.env -= step;
              } else
                n.env =
                    std::min(4096u, n.env + (n.sample >= 64
                                                 ? 384 / (1 + attack[page.slot])
                                                 : 64));
              mix += ((tone * int(n.env)) >> 12) * int(n.velocity) >> 8;
              return false;
            });
        page.notes.erase(end, page.notes.end());
        if (!page.notes.empty())
          page.tail = 128;
        if (!page.tail)
          continue;
        Sample x = clip(mix);
        for (unsigned k = 0; k < 2; k++)
          x = detail::process(page.fx[k], p.insert[k], x, p.amount[k]);
        int amp = (int(x) * int(page.tail) * int(volume[page.slot])) >> 14;
        left += (amp * int(127 - p.pan)) >> 7;
        right += (amp * int(p.pan)) >> 7;
        if (page.notes.empty() && !--page.tail) {
          page.fx[0] = {};
          page.fx[1] = {};
        }
      }
      *lr++ = clip(left);
      *lr++ = clip(right);
    }
    now += frames;
    reclaim();
  }
};
} // namespace mm159
