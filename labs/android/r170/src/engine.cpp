// R170 owns Android I/O only. All live calls are serialized on Engine.class.
#include "player.hpp"
#include "vendor/r160/score.hpp"
#include "wave.hpp"
#include <algorithm>
#include <cstring>
#include <jni.h>
#include <memory>
#include <string>
#include <vector>
using namespace mm164;
#define JNI(n) extern "C" JNIEXPORT
#define NAME(n) Java_org_minimidi_crossing_Engine_##n
extern "C" {
unsigned start(unsigned, unsigned), footprint(), sizeOut(), rows(), maximum();
Byte *input(), *output(), *trace();
short *audio();
}
extern bool prepareBank(const Byte *, unsigned, const char *, unsigned, std::vector<Byte> &);
namespace {
constexpr unsigned Max = INT32_MAX; // Java byte array representation
constexpr unsigned TapePages = Max / 2048;
constexpr unsigned Send = 121;
using Bytes = std::vector<Byte>;
struct Deck {
  struct Take {
    unsigned id = 0;
    std::vector<std::array<Byte,2048>> data;
  } take[3];
  Bytes image;
  Ticket ticket[6]{};
  unsigned serial = 0;
  std::vector<int> queue;
  unsigned events = 0;
  int cable = 0, note = 0, velocity = 0;
  bool dub = false;
  int source = -1, destination = -1;
  // Touch ownership ends before merging. Release local contacts on pause
  // even if Android suspends WebView before its pointer-cancel callback.
  Byte held[16][128]{}, wrapped[128]{};
  void release() {
    for (int n = 0; n < 128; n++) {
      for (int i = 0; i < 16; i++)
        if (held[i][n]) {
          p.play(i + 1, 128, n, 0);
          held[i][n] = 0;
        }
      if (wrapped[n]) {
        p.piano.input(p.frame(), 128, n, 0, 1);
        wrapped[n] = 0;
      }
    }
    p.panel(0, 0, 176, 123, 0);
  }
  Player p;
  Deck() : p({this, observe, external, {this, TapePages, read, write, sync}}) {}
  static void observe(void *ctx, Byte slot, const Event &e) {
    auto &d = *static_cast<Deck *>(ctx);
    d.events++;
    d.cable = slot;
    d.note = e.a;
    d.velocity = e.b;
  }
  static bool post(void *ctx, const Event &e) {
    auto &d = *static_cast<Deck *>(ctx);
    d.queue.push_back(e.status << 16 | e.a << 8 | e.b);
    return true;
  }
  static void external(void *ctx, const p85::Event &e) {
    auto &d = *static_cast<Deck *>(ctx);
    if (post(ctx, {e.frame, e.status, e.data1, e.data2}))
      d.queue.back() |= int(e.target) << 24;
  }
  static bool sync(void *, unsigned) { return true; } // RAM until Save As
  static bool read(void *ctx, unsigned id, unsigned page, Byte *bytes) {
    auto &d = *static_cast<Deck *>(ctx);
    for (auto &t : d.take)
      if (t.id == id && page < t.data.size()) {
        memcpy(bytes, t.data[page].data(), 2048);
        return true;
      }
    return false;
  }
  static bool write(void *ctx, unsigned id, unsigned page, const Byte *bytes) {
    auto &d = *static_cast<Deck *>(ctx);
    if (page >= TapePages)
      return false;
    for (auto &t : d.take)
      if (t.id == id) {
        if(page>=t.data.size())t.data.resize(page+1);
        memcpy(t.data[page].data(), bytes, 2048);
        return true;
      }
    for (auto &t : d.take)
      if (!page && (!t.id || (t.id != d.p.tape.take() && t.id != d.p.tape.previous()))) {
        t.id = id;
        if(page>=t.data.size())t.data.resize(page+1);
        memcpy(t.data[page].data(), bytes, 2048);
        return true;
      }
    return false;
  }
  unsigned next() {
    do
      ++serial;
    while (!serial || serial == p.tape.take() || serial == p.tape.previous());
    return serial;
  }
  bool attachOut() {
    Ticket out;
    return p.graph.attach({Send, r158::MidiOut, r158::Path::OS}, {this, post}, out) == Code::Ok;
  }
  bool open() {
    if (!p.open(mm161::Source::bytes(image.data(), image.size())))
      return false;
    serial = std::max(p.tape.take(), p.tape.previous());
    for (unsigned i = 0; i < 6; i++)
      if (p.attach(101 + i, ticket[i]) != Code::Ok)
        return false;
    return p.graph.patch().find(Send) == r158::none || attachOut();
  }
};
std::unique_ptr<Deck> deck;
std::string info;
void error(const char *msg) { info = msg ? msg : "Refused. Check the current selection."; }
jbyteArray bytes(JNIEnv *env, const void *ptr, unsigned n) {
  auto out = env->NewByteArray(n);
  if (out && n)
    env->SetByteArrayRegion(out, 0, n, static_cast<const jbyte *>(ptr));
  return out;
}
unsigned save(Bytes &b) {
  auto &p = deck->p;
  // Copy retained media, the two committed takes and serialized project state.
  uint64_t need=deck->image.size()+4096ull*((p.tape.frames()+479ull)/480)+
      sizeof(Player)+sizeof(live::Snapshot)+studio::score_io::maxBytes+65536;
  if(need>Max){error("Project exceeds Android byte array size");return 0;}
  b.resize(need);
  auto n = p.save(mm161::Sink::bytes(b.data(), b.size()), p.project.version() + 1);
  if (!n)
    error(p.error ? p.error : "Project could not be saved");
  b.resize(n);
  return n;
}
bool swapProject(Bytes &data) {
  std::unique_ptr<Deck> d(new Deck);
  d->image.swap(data);
  if (!d->open()) {
    error(d->p.error ? d->p.error : "Unsupported endpoints");
    return false;
  }
  if (deck)
    deck->p.panic();
  deck.swap(d);
  info.clear();
  return true;
}
bool sample(Bytes &wav, int slot) {
  Bytes prior;
  if (!save(prior))
    return false;
  mm161::Project project;
  if (project.open(prior.data(), prior.size()) != mm161::Status::ok)
    return false;
  const char *target = assets[slot - 15];
  if(prior.size()+uint64_t(wav.size())>Max)return false;
  Bytes next(prior.size()+wav.size());
  mm161::Builder b(next.data(), next.size(), project.version() + 1);
  for (unsigned i = 0; i < project.count(); i++) {
    auto name = project.at(i)->name;
    if (strcmp(name, target) && !b.copy(project, name))
      return false;
  }
  if (!b.add(target, wav.data(), wav.size()))
    return false;
  auto n = b.finish();
  mm161::Project test;
  mm161::Stream stream;
  if (!n || test.open(next.data(), n) != mm161::Status::ok ||
      stream.load(test, target, 60) != mm161::Status::ok)
    return false;
  next.resize(n);
  return swapProject(next);
}
bool action(int op, int a, int b, int c) {
  auto &d = *deck;
  auto &p = d.p;
  auto &t = p.tape;
  auto &k = p.piano;
  p.clearError();
  auto tape = [](mm160::Status s) {
    if (s == mm160::Status::ok)
      return true;
    error(mm160::reason(s));
    return false;
  };
  auto rack = [](Status s) {
    if (s == Status::ok)
      return true;
    error(mm159::reason(s));
    return false;
  };
  auto graph = [](Code s) {
    if (s == Code::Ok)
      return true;
    error(r158::reason(s));
    return false;
  };
  if (op >= 101 && op <= 106) {
    if (a < 128 || a > 255 || unsigned(b) > 127 || unsigned(c) > 127)
      return false;
    auto &panel = p.a.panel;
    int action = panel.action, token = -1;
    if (op == 103 && a == 144 && c && b < 40 && action >= 0) {
      int i = live::coord(b);
      if (panel.page == live::Scenes)
        token = 4096 + i % 8 * 256 + i / 8 * 32;
      else if (panel.isStep(i)) {
        auto cell = panel.stepTarget(i);
        token = cell.track * 256 + cell.slot * 32 + cell.index;
      }
    }
    bool ok = graph(p.receive(d.ticket[op - 101], a, b, c)) && p.good();
    if (ok && token >= 0 && panel.action < 0) {
      if (!action) {
        d.source = token;
        d.destination = -1;
      } else if (action == 1)
        d.destination = token;
    }
    return ok;
  }
  switch (op) {
  case 0:
    if (!a) {
      d.dub = false;
      d.release();
      p.panic();
      d.queue.clear();
    } else if (p.graph.muted() && !p.resume())
      return false;
    p.enabled = a;
    return true;
  case 1:
    d.dub = false;
    d.release();
    p.panic();
    d.queue.clear();
    return true;
  case 2:
    return p.resume();
  case 3:
    if (p.graph.muted())
      return false;
    if (a == 2 && !rack(p.activate(10)))
      return false;
    if (a)
      p.song.play();
    else
      p.song.stop();
    return true;
  case 4:
    if(unsigned(a)>3)return false;
    for(int i=0;i<2;++i)
      if((a&(1<<i)) && p.rack.applied(15+i) && !rack(p.disable(15+i)))return false;
    return p.streams(a);
  case 5:
    if (!a) {
      d.dub = false;
      t.stop();
      return true;
    }
    return tape(t.play());
  case 6:
    return unsigned(a) < 32 && bool(p.song.seek(a * mini::step));
  case 7:
    return !t.active() && a > 0 && unsigned(a) <= INT32_MAX / 48000 && tape(t.record(d.next(), 48000 * a));
  case 8:
    if (!t.active() || t.pending() || !t.take())
      return false;
    d.dub = true;
    return true;
  case 9:
    return tape(t.undo());
  case 10:
    if (a < 1 || a > 16)
      return false;
    if(a>=15 && b>=0 && (p.settings.streams & (1<<(a-15)))) {
      if(!p.streams(p.settings.streams & ~(1<<(a-15))))return false;
    }
    if (b>=16 && b<152 && !mm159::gmPcm.empty()) {
      auto patch=mm159::instrument(0);
      memcpy(patch.voice.literal[0],"TGM",3);
      patch.voice.literal[0][3]=b-16;
      return rack(p.activate(a,&patch,c));
    }
    if (b>=8 && b<16) {
      auto patch=mm159::instrument(b-8);
      return rack(p.activate(a,&patch,c));
    }
    return rack(b == -2           ? p.disable(a)
                : b == -1         ? p.activate(a, nullptr, c)
                : unsigned(b) < 7 ? p.program(a, Sound(b), c)
                                  : Status::invalid);
  case 31: { // New built-in arrangements only. Never change an opened project.
    for(unsigned i=0;i<8;i++){
      unsigned slot=columns[i];
      if(i==0){
        if(!rack(p.program(slot,Sound::Kit)))return false;
      }else{
        auto patch=mm159::instrument(i-1);
        if(!rack(p.activate(slot,&patch)))return false;
      }
    }
    if(!rack(p.program(9,Sound::Brass)) || !rack(p.program(11,Sound::Script)) ||
       !rack(p.program(12,Sound::Hybrid)) || !rack(p.program(13,Sound::Velvet)) ||
       !rack(p.program(14,Sound::Cascade)))return false;
    auto glass=mm159::instrument(7);
    return rack(p.activate(8,&glass));
  }
  case 33: // Select a clip without launching it or breaking its chain.
  case 34: // Packed base-eight scene indices, earliest first.
  case 35: {
    if(p.song.transport().playing || p.song.transport().recorder>=0){
      error("Stop playback and finish recording first");return false;
    }
    if(op==33){
      if(unsigned(a)>=8 || unsigned(b)>=5)return false;
      auto &panel=p.a.panel;
      panel.setPage(11);
      panel.focus(a);
      panel.pattern=b;
      return true;
    }
    if(op==34){
      int order[mini::maxChain]{};
      if(b<1 || b>mini::maxChain)return false;
      for(int i=0;i<b;i++){
        order[i]=(a>>(3*i))&7;
        if(order[i]>=5)return false;
      }
      p.song.stop();
      for(int tr=0;tr<8;tr++)p.song.chain(tr,order,b);
    }else{
      if(unsigned(a)>=5 || b<1 || b>32)return false;
      for(int tr=0;tr<8;tr++)if(p.song.pattern({tr,a}).freeFrames){
        error("Free-time pattern cannot be resized");return false;
      }
      for(int tr=0;tr<8;tr++){
        auto pat=p.song.pattern({tr,a});
        pat.length=b*mini::step;
        if(!p.song.pattern({tr,a},pat))return false;
      }
    }
    return p.heads();
  }
  case 32:
    if (unsigned(a) >= 64 || unsigned(b) > 100) return false;
    mm159::attenuation[a] = 100 - b;
    return true;
  case 30: // Select the playable drum bank without editing the sequence.
    if(unsigned(a)>7)return false;
    p.set.song.kit=a;
    return true;
  case 11:
    return a >= 1 && a <= 16 && unsigned(b) <= 6 && unsigned(c) <= 6 && rack(p.configure(a, b, c));
  case 12:
    if (a < 1 || a > 16 || unsigned(b) > 127 || unsigned(c) > 127)
      return false;
    if (!c && !d.held[a - 1][b])
      return true;
    d.held[a - 1][b] = c;
    return p.play(a, c ? 144 : 128, b, c);
  case 13:
    if (unsigned(a) > 127 || unsigned(b) > 127)
      return false;
    if (!b && !d.wrapped[a])
      return true;
    d.wrapped[a] = b;
    return k.input(p.frame(), b ? 144 : 128, a, b, 1);
  case 27:
    d.release();
    return true;
  case 14:
    return k.latch(p.frame(), a);
  case 15:
    return k.sustain(p.frame(), a);
  case 16:
    k.lights(a);
    return true;
  case 17: {
    if (a < 25 || a > 88 || unsigned(b) > 3 || c < 1 || c >= 128)
      return false;
    auto profile = k.profile();
    profile.count = a;
    profile.pedals = b;
    profile.scene.split = c;
    profile.first = std::clamp(c - a / 2, 0, 128 - a);
    if (a == 88 && c > 21 && c < 109)
      profile.first = 21;
    return k.attach(p.frame(), profile);
  }
  case 18:
    return k.reset(p.frame());
  case 19: {
    if (unsigned(a) > 1 || unsigned(b) > 14)
      return false;
    (a ? p.b : p.a).panel.setPage(b);
    return true;
  }
  case 20: {
    if (a < 101 || a > 106)
      return false;
    auto &ticket = d.ticket[a - 101];
    if (!graph(p.detach(ticket)))
      return false;
    return graph(p.attach(a, ticket, b ? r158::Path::UsbHost : r158::Path::OS));
  }
  case 21:
  case 22:
  case 23:
  case 24: {
    auto patch = p.graph.patch();
    auto i = patch.find(Keys);
    if (i == r158::none || a < 0 || a > 16 || unsigned(b) > 65535)
      return false;
    auto &in = patch.port[i];
    if (op == 21) {
      if (a)
        in.in.cables[a - 1] = b;
      else
        in.in.system = b;
    } else if (op == 24) {
      if (a >= patch.routes || b > 256)
        return false;
      patch.audio[a].gain = b;
    } else {
      auto out = patch.find(Send);
      bool add = out == r158::none;
      if (add)
        out = patch.add(Send, r158::MidiOut);
      if (out == r158::none)
        return false;
      if (op == 22) {
        if (a)
          patch.port[out].out.channels[a - 1] = b;
        else
          patch.port[out].out.system = b;
      } else {
        auto mask = bit(out + 1);
        for (auto m : {&in.thru, &in.thruSystem})
          *m = b ? (*m | mask) : (*m & ~mask);
      }
      if (!graph(p.graph.apply(patch)))
        return false;
      return !add || d.attachOut();
    }
    return graph(p.graph.apply(patch));
  }
  case 28: { // The same strip transaction used by the APC, including rollback.
    if (unsigned(a) >= 8 || unsigned(b) > 127 || unsigned(c) > 1)
      return false;
    auto &set = p.set;
    auto &state = static_cast<apc::State &>(set);
    set.before = state;
    auto &strip = set.song.strip[a];
    if (c)
      strip.mute = !!b;
    else
      strip.volume = b;
    if (auto reason = set.apply(set.context, p.frame(), set.before, state)) {
      state = set.before;
      error(reason);
      return false;
    }
    return true;
  }
  case 29: {
    auto &panel = p.a.panel;
    if (unsigned(a) > 1 || (!panel.stepsPage() && panel.page != live::Scenes))
      return false;
    panel.action = a;
    panel.confirm = -1;
    return true;
  }
  case 25:
    if (p.song.transport().recorder >= 0) {
      p.song.endTake();
      return true;
    }
    if(unsigned(a)>=8||p.graph.muted())return false;
    if(!p.song.transport().playing)p.song.play();
    return bool(p.song.overdub(a));
  case 26:
    return unsigned(a) < 2 && unsigned(b) < 128 && unsigned(c) < 128 &&
           k.control(p.frame(), {a ? p85::Action::Beat : p85::Action::Phrase, b}, c != 0);
  }
  return false;
}
} // namespace
JNI(font) jboolean NAME(font)(JNIEnv *e,jclass,jbyteArray data) {
  if(e->GetArrayLength(data)<mm159::sfOffset+mm159::sfBytes)return false;
  mm159::gmPcm.resize(mm159::sfBytes/2);
  e->GetByteArrayRegion(data,mm159::sfOffset,mm159::sfBytes,(jbyte*)mm159::gmPcm.data());
  return !e->ExceptionCheck();
}
JNI(bank) jboolean NAME(bank)(JNIEnv *e,jclass,jbyteArray data) {
  size_t size=e->GetArrayLength(data), at=0;
  Bytes b(size);
  e->GetByteArrayRegion(data,0,size,(jbyte*)b.data());
  for(auto &pcm:mm159::bank){
    if(at+4>size)return false;
    uint32_t count;
    memcpy(&count,b.data()+at,4);at+=4;
    if(!count || count>(size-at)/2)return false;
    pcm.resize(count);
    memcpy(pcm.data(),b.data()+at,2*count);
    at+=2*count;
  }
  return at==size;
}
JNI(open) jboolean NAME(open)(JNIEnv *e, jclass, jbyteArray data, jint slot, jstring lib, jint preset) {
  if (!data)
    return false;
  unsigned n = e->GetArrayLength(data);
  if (!n || n > Max) {
    error("Select a nonempty file");
    return false;
  }
  Bytes buffer(n);
  e->GetByteArrayRegion(data, 0, n, (jbyte *)buffer.data());
  if (!slot)
    return swapProject(buffer);
  if (!deck || (slot != 15 && slot != 16))
    return false;
  if (lib) {
    Bytes wave;
    auto name = e->GetStringUTFChars(lib, nullptr);
    bool ok = prepareBank(buffer.data(), n, name, preset, wave);
    e->ReleaseStringUTFChars(lib, name);
    if (!ok) {
      error("Cannot prepare this preset at C4");
      return false;
    }
    buffer.swap(wave);
  }
  if (!normalizeWave(buffer) || !sample(buffer, slot)) {
    error("Check PCM16 or PCM24 WAV, project space and recording status");
    return false;
  }
  return true;
}
JNI(save) jbyteArray NAME(save)(JNIEnv *e, jclass) {
  Bytes b;
  if (!deck || !save(b))
    return nullptr;
  return bytes(e, b.data(), b.size());
}
JNI(cmd) jboolean NAME(cmd)(JNIEnv *, jclass, jint op, jint a, jint b, jint c) {
  if (!deck)
    return false;
  info.clear();
  bool ok = action(op, a, b, c);
  if (!ok && info.empty())
    error(deck->p.error);
  return ok;
}
JNI(message) jstring NAME(message)(JNIEnv *e, jclass) { return e->NewStringUTF(info.c_str()); }
JNI(render) jint NAME(render)(JNIEnv *e, jclass, jshortArray out) {
  short pcm[960]{};
  if (!deck || e->GetArrayLength(out) != 960)
    return -1;
  auto &d = *deck;
  auto &t = d.p.tape;
  if (d.dub && t.cursor() == 0) {
    d.dub = false;
    if (t.active() && t.overdub(d.next()) != mm160::Status::ok)
      error("Overdub refused");
  }
  if (!d.p.render(pcm, 480))
    error(d.p.error);
  e->SetShortArrayRegion(out, 0, 960, pcm);
  int peak = 0;
  for (auto v : pcm)
    peak = std::max(peak, std::abs(int(v)));
  return peak;
}
JNI(drain) jint NAME(drain)(JNIEnv *e, jclass, jintArray out) {
  if (!deck)
    return 0;
  auto &d = *deck;
  int n = std::min(int(d.queue.size()), e->GetArrayLength(out));
  if(n)e->SetIntArrayRegion(out, 0, n, d.queue.data());
  d.queue.erase(d.queue.begin(),d.queue.begin()+n);
  return n;
}
JNI(view) void NAME(view)(JNIEnv *e, jclass, jintArray out, jbyteArray lamps, jint which) {
  if (!deck || unsigned(which) > 1 || e->GetArrayLength(out) < 320 || e->GetArrayLength(lamps) < 293)
    return;
  auto &d = *deck;
  auto &p = d.p;
  auto &k = p.piano;
  auto &panel = (which ? p.b : p.a).panel;
  apc::Feedback f{};
  p.feedback(which, f);
  e->SetByteArrayRegion(lamps, 0, 293, (jbyte *)&f);
  auto h = mm160::position(p.song, panel.t);
  auto &profile = k.profile();
  auto &s = k.state();
  auto &g = p.graph.patch();
  auto &t = p.tape;
  int v[352] = {int(p.frame()),
                p.enabled,
                p.graph.muted(),
                g.enabled,
                int(p.rack.demand().pages),
                int(p.rack.demand().voices),
                h.playing,
                int(h.step),
                int(h.window(4, panel.beat * 4)),
                int(h.beat),
                panel.page,
                panel.t,
                int(p.selection(which)),
                p.settings.streams,
                int(t.take()),
                t.active(),
                t.pending(),
                int(t.cursor()),
                d.dub,
                int(p.project.version()),
                profile.first,
                profile.count,
                profile.scene.split,
                profile.pedals,
                s.commands(),
                s.sustain,
                s.hand,
                s.loops,
                s.click,
                s.drums,
                p.song.transport().recorder,
                int(d.events),
                d.cable,
                d.note,
                d.velocity,
                int(p.rejected),
                int(p.song.rows()),
                int(t.previous()),
                profile.lights,
                profile.scene.parts[0].program,
                profile.scene.parts[1].program,
                int(sizeof(Player))};
  for (int i = 0; i < profile.count; i++) {
    auto key = k.key(profile.first + i);
    v[48 + i] = int(key.rgb) | (int(key.held || key.touched || key.selected) << 24);
    v[136 + i] = int(key.role.action) * 256 + key.role.index;
  }
  for (int i = 0; i < 16; i++)
    v[224 + i] = g.port[g.find(Keys)].in.cables[i];
  for (int i = 0; i < g.routes && i < 16; i++)
    v[240 + i] = g.audio[i].gain;
  for (int i = 0; i < 16; i++) {
    auto &s = p.settings.slot[i];
    v[256 + i] = 7;
    for (int j = 0; j < 7; j++)
      if (!memcmp(&s.patch.voice, &mm159::stock(Sound(j))->voice, sizeof s.patch.voice) &&
          !memcmp(s.patch.insert, mm159::stock(Sound(j))->insert, sizeof s.patch.insert))
        v[256 + i] = j;
    if(int gm=mm159::programGM(s.patch);gm>=0)v[256+i]=16+gm;
    else if(int tone=mm159::pocket(s.patch);tone>=0)v[256+i]=8+tone;
    else if(s.patch.voice.kind==mm159::Drum)v[256+i]=5;

    v[272 + i] = s.minimum;
    v[288 + i] = s.limit;
  }
  v[45] = p.set.song.kit;
  v[46] = panel.visibleBeat();
  v[42] = g.port[g.find(Keys)].in.system;
  v[43] = g.port[g.find(Keys)].thru != 0;
  auto oi = g.find(Send);
  if (oi != r158::none) {
    v[44] = g.port[oi].out.system;
    for (int i = 0; i < 16; i++)
      v[304 + i] = g.port[oi].out.channels[i];
  }
  for (int i = 0; i < 8; ++i) {
    auto &strip = p.set.song.strip[i];
    v[320+i] = strip.volume;
    v[328] |= strip.mute << i;
    auto &x = p.set.song.strip[panel.bank == 3 ? panel.t : i];
    int params[] = {x.tone,x.attack,x.release,x.volume,x.pan,x.x,x.y};
    v[329+i] = i == 7 ? p.set.song.master : panel.bank == 3 ? params[i] :
        panel.bank == 0 ? x.volume : panel.bank == 1 ? x.pan : panel.bank == 2 ? x.x : x.y;
  }
  v[337] = panel.bank;
  v[338] = panel.action;
  v[339] = panel.confirm;
  v[340] = panel.copyKind;
  v[341] = panel.pattern;
  v[342] = d.source;
  v[343] = d.destination;
  auto first=p.song.head(0);
  v[344]=first.count;
  for(int i=0;i<first.count;i++)v[345]|=first.chain[i]<<(3*i);
  for(int tr=0;tr<8;tr++){
    auto head=p.song.head(tr);
    if(head.count!=first.count || !std::equal(head.chain,head.chain+head.count,first.chain))
      v[344]=-1;
    for(int j=0;j<5;j++){
      auto len=p.song.pattern({tr,j}).length;
      if(!tr)v[346+j]=len/mini::step;
      if(v[346+j]*mini::step!=len)v[346+j]=-1;
    }
  }
  v[351]=first.slot;
  e->SetIntArrayRegion(out,0,std::min(352,int(e->GetArrayLength(out))),v);
}
// The unmodified reference driver is linked alongside the live player.
JNI(replay) jint NAME(replay)(JNIEnv *e, jclass, jbyteArray data) {
  auto n = e->GetArrayLength(data);
  if (n > 600000)
    return -1;
  e->GetByteArrayRegion(data, 0, n, (jbyte *)input());
  return start(n, 480);
}
JNI(result) jbyteArray NAME(result)(JNIEnv *e, jclass, jint part) {
  if (part == 0)
    return bytes(e, trace(), rows() * 12);
  if (part == 1)
    return bytes(e, audio(), 1600000);
  return bytes(e, output(), sizeOut());
}
JNI(profile) jbyteArray NAME(profile)(JNIEnv *e, jclass, jlong id) {
  auto p = deck->p.piano.profile();
  if (id)
    p.device = uint64_t(id);
  Byte buf[p85::maxBytes];
  auto n = p85::save(p, buf, sizeof buf);
  return n ? bytes(e, buf, n) : nullptr;
}
JNI(restore) jboolean NAME(restore)(JNIEnv *e, jclass, jbyteArray data, jlong id) {
  unsigned n = e->GetArrayLength(data);
  if (n > p85::maxBytes)
    return false;
  Byte buf[p85::maxBytes];
  e->GetByteArrayRegion(data, 0, n, (jbyte *)buf);
  p85::Profile p;
  auto &live = deck->p;
  return p85::load(p, buf, n) && live.piano.attach(live.frame(), id ? uint64_t(id) : p.device, p);
}
