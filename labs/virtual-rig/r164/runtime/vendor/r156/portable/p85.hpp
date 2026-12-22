#pragma once
#include <initializer_list>
#include "profile.hpp"

// Portable transcription of Jill's P-85 chart and the Pocket implementation
// in labs/p85-wrap at c687c5a. No OS, browser, device or allocator dependency.
namespace p85 {
enum class Action : Byte {
  Play,
  Lower,
  Store,
  Upper,
  Preset,
  Output,
  Channel,
  BankLow,
  BankHigh,
  VoiceDown,
  VoiceUp,
  ResetPitch,
  OctaveDown,
  OctaveUp,
  Down,
  Up,
  Scale,
  Value,
  Arp,
  Phrase,
  Drums,
  Beat,
  Click,
  Meter,
  Tempo,
  Time,
  Accent,
  Page,
  KitDown,
  KitUp,
  Drum,
  Silent
};
struct Role {
  Action action = Action::Play;
  Byte index = 0; // zero based, except Drum = original GM note
  constexpr Role(Action a = Action::Play, int i = 0) : action(a), index(Byte(i)) {}
};
enum class Kind : Byte { Local, Drum, External, Sustain, Record, Step, Flash, Pulse, Refused };
enum class Error : Byte {
  None,
  InvalidProfile,
  WrongDevice,
  Inactive,
  BadInput,
  TimeReversed,
  ContactsFull,
  PatternFull,
  RecordingBusy,
  SceneDenied,
  EmptyPreset
};
struct Event {
  Frame frame;
  Kind kind;
  Byte target, status, data1, data2;
  Byte length() const { return status == 0 ? 0 : ((status & 240) == 192 ? 2 : 3); }
  // Common rigs receive unmodified GM notes. Only the Pocket adapter
  // projects them onto its particular eight groups of eight hits.
  Byte pocketNote() const {
    static constexpr Byte kit[] = {50, 57, 51, 59, 39, 42, 43, 49, 44, 36, 39, 37, 45, 53, 48, 38,
                                   40, 46, 52, 54, 60, 68, 62, 76, 70, 78, 58, 87, 86, 66, 94, 47,
                                   98, 65, 57, 55, 73, 81, 69, 61, 74, 82, 63, 71, 90, 75, 79, 95,
                                   99, 91, 83, 77, 85, 50, 58, 87, 90, 98, 67, 48, 56};
    return kind == Kind::Drum && data1 >= 27 && data1 <= 87 ? kit[data1 - 27] : data1;
  }
};
struct Key {
  Role role{};
  int8_t shift = 0;
  bool selected = false, held = false, sustained = false, recording = false, touched = false;
  uint32_t rgb = 0;
};
struct State {
  Byte hand = 0, page = 0, loops = 0;
  bool latched = false, modifier = false, sustain = false, middle = false;
  bool drums = false, click = false;
  Role recording{};
  int8_t step = -1;
  bool commands() const { return latched || modifier; }
};
struct Mirror {
  Byte note = 0, velocity = 0, channel = 0;
  bool pedal[3]{};
};
using Sink = void (*)(void *, const Event &);
using Admit = bool (*)(void *, const Scene &);

class Surface {
  using A = Action;
  static constexpr Frame never = ~Frame(0);
  static constexpr uint16_t silent = 0xffff;
  static constexpr int limit = 96;
  enum Flag : Byte { Musical = 1, Arpeggiated = 2, Escape = 4, Used = 8, Tapping = 16 };
  struct Press {
    Frame at = 0;
    uint16_t id = 0, sound = silent, high = 0;
    int16_t pitch = 0;
    Role role{};
    Byte hand = 0, velocity = 0, flags = 0, digit = 255;
    Byte note() const { return id & 127; }
    bool is(Flag flag) const { return flags & flag; }
  };
  struct Voice {
    uint16_t sound, refs;
  };
  struct Capture {
    uint16_t id = silent;
    Frame start = never;
    int root = 0;
    bool full = false;
    Pattern take{};
  };
  Profile p_{};
  State state_{};
  Mirror mirror_{};
  Capture capture_{};
  uint32_t rate_;
  Sink sink_;
  void *context_;
  Admit admit_;
  bool attached_ = true;
  Error error_ = Error::None;
  Frame now_ = 0, due_ = never, next_ = never, gateEnd_ = never, lastTap_ = never;
  Frame lastProgram_ = never;
  int quickBase_ = 0, quickSign_ = 0, quickCount_ = 0, quickHand_ = 0;
  unsigned phase_ = 0, phaseTempo_ = 0;
  uint64_t step_ = 0, cursors_[2]{};
  Press keys_[limit]{};
  int used_ = 0;
  // At most one held sound per contact, 128 different gate pitches per
  // hand and one synchronous drum strike. Voices stay in attack order.
  Voice voices_[limit + 257]{};
  int sounding_ = 0;
  uint16_t gates_[2][128]{};
  unsigned gateCount_[2]{};
  Byte loopOrder_[5]{}, loopHand_[5]{}, loopCount_ = 0;
  uint32_t patches_[16][16]{};
  Byte pedals_[256]{};
  unsigned pedalCount_ = 0;
  uint16_t held_[128]{}, sustained_[128]{}, command_[128]{};

  static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
  Frame ms(unsigned n) const { return (Frame(rate_) * n + 999) / 1000; }
  void send(Kind kind, Byte target = 0, Byte status = 0, Byte a = 0, Byte b = 0) {
    sink_(context_, {now_, kind, target, status, a, b});
  }
  bool fail(Error e) {
    error_ = e;
    send(Kind::Refused, Byte(e));
    return false;
  }
  Press *findId(uint16_t id) {
    for (int i = 0; i < used_; ++i)
      if (keys_[i].id == id)
        return &keys_[i];
    return nullptr;
  }
  int index(A action) const {
    for (int i = 0; i < used_; ++i)
      if (keys_[i].role.action == action)
        return i;
    return -1;
  }
  bool has(A a) const { return index(a) >= 0; }
  A selector() const {
    for (auto a : {A::Output, A::Channel, A::BankLow, A::BankHigh})
      if (has(a))
        return a;
    return A::Play;
  }
  bool compact() const { return p_.count < 88; }
  bool inRange(int n) const { return n >= p_.first && n < p_.first + p_.count; }
  bool kitMode() const { return state_.drums || state_.recording.action == A::Beat; }
  bool editing() const { return state_.commands() || kitMode() || has(A::Click) || has(A::Meter); }
  bool choosing() const { return state_.commands() && has(A::Scale); }
  int drumKey(int n) const { return n - p_.first + (compact() ? p_.drumBase - 2 : 21); }
  int accidental(int n) const {
    static constexpr Byte flats[] = {11, 4, 9, 2, 7}, sharps[] = {5, 0, 7, 2, 9, 4};
    int value = p_.scene.parts[n >= p_.scene.split].scale;
    if (value >= 0) {
      for (int i = 0; i < 5 - value; ++i)
        if (n % 12 == flats[i])
          return -1;
      for (int i = 0; i < value - 5; ++i)
        if (n % 12 == sharps[i])
          return 1;
    }
    return 0;
  }
  Role rhythm(int i) const {
    if (i == 0)
      return A::Drums;
    if (i >= 6)
      return i == 6 ? A::Click : A::Meter;
    return {has(A::Click) ? A::Tempo : has(A::Meter) ? A::Time : A::Beat, i - 1};
  }
  Role role(int n) const {
    static constexpr A pitches[] = {A::VoiceDown, A::VoiceUp, A::ResetPitch, A::OctaveDown,
                                    A::OctaveUp,  A::Down,    A::Up};
    static constexpr A numeric[] = {A::Output, A::Channel, A::BankLow, A::BankHigh};
    static constexpr A hands[] = {A::Lower, A::Store, A::Upper, A::Preset};
    if (!inRange(n))
      return A::Silent;
    const int i = n - p_.first, end = i - p_.count + 8;
    if (!editing())
      return A::Play;
    if (end >= 1 && end <= 5 && (has(A::Click) || has(A::Meter)))
      return rhythm(end);
    if (has(A::Meter) && !has(A::Click)) {
      if (compact() && i == 4)
        return A::Page;
      int k = compact() ? (i < 4 ? i + (has(A::Page) ? 4 : 0) : -1) : i - 63;
      if (k >= 0 && k < 7)
        return {A::Accent, k};
    }
    if (kitMode()) {
      if (end >= 0)
        return rhythm(end);
      if (compact() && i < 2)
        return i ? A::KitUp : A::KitDown;
      int k = drumKey(n);
      return k >= 27 && k <= 87 ? Role(A::Drum, k) : Role(A::Silent);
    }
    bool entering = selector() != A::Play;
    if (compact()) {
      if (choosing()) {
        if (i < 5)
          return {A::Value, i};
        if (end > 0)
          return {A::Value, end + 4};
      }
      if (i == 4)
        return A::Page;
      if (entering && end >= 0)
        return {A::Value, end + (has(A::Page) ? 8 : 0)};
      if (i < 4)
        return state_.page == 1 ? numeric[i] : hands[i];
      if (end < 0)
        return A::Play;
      switch (state_.page) {
      case 0:
        return end == 0 ? A::Scale : pitches[end - 1];
      case 1:
        if (!end)
          return A::Arp;
        if (end < 5)
          return {A::Phrase, end - 1};
        return end == 5 ? A::Lower : end == 6 ? A::Upper : A::Drums;
      case 2:
        return rhythm(end);
      default:
        return {A::Preset, (state_.page - 3) * 8 + end};
      }
    }
    if (i < 3)
      return hands[i];
    if (i < 27)
      return {A::Preset, i - 3};
    if (i < 51)
      return A::Play;
    if (i < 55)
      return numeric[i - 51];
    if (i < 62)
      return pitches[i - 55];
    if (i == 62)
      return A::Scale;
    if (i < 75 || (entering && i < 79))
      return {A::Value, i - 63};
    if (i == 75)
      return A::Arp;
    if (i < 80)
      return {A::Phrase, i - 76};
    return rhythm(end);
  }

  bool selected(Role r) const {
    const auto &a = p_.scene.parts[state_.hand];
    unsigned i = r.index;
    switch (r.action) {
    case A::Lower:
      return !state_.hand;
    case A::Upper:
      return state_.hand;
    case A::Arp:
      return a.arp;
    case A::Phrase:
      return i == a.slot;
    case A::Drums:
      return state_.drums;
    case A::Beat:
      return state_.loops & (1u << i);
    case A::Click:
      return state_.click;
    case A::Preset:
      return p_.saved & (1u << i);
    case A::Tempo:
      return p_.pulse.tempo == tempos[i];
    case A::Time:
    case A::Accent:
      for (int j = 0; j < p_.pulse.count; ++j) {
        auto m = p_.pulse.meters[j];
        if (r.action == A::Time ? m == i : bool(p_.pulse.accents[m] & (1u << i)))
          return true;
      }
      break;
    case A::Value:
      if (choosing())
        return int(i) == a.scale;
      switch (selector()) {
      case A::Output:
        return a.output == i;
      case A::Channel:
        return a.channel == i;
      case A::BankLow:
        return (a.bank & 15u) == i;
      case A::BankHigh:
        return ((a.bank >> 4) & 15u) == i;
      default:
        break;
      }
      break;
    default:
      break;
    }
    return false;
  }

  void pedalOn(Byte dest) {
    for (unsigned i = 0; i < pedalCount_; ++i)
      if (pedals_[i] == dest)
        return;
    pedals_[pedalCount_++] = dest;
    send(Kind::External, dest >> 4, 176 + (dest & 15), 64, 127);
  }
  void setup(int h) {
    auto &a = p_.scene.parts[h];
    if (a.output < 2)
      return;
    auto &last = patches_[a.output][a.channel];
    const uint32_t patch = 1u + 128u * a.bank + a.program;
    if (last != patch) {
      last = patch;
      send(Kind::External, a.output, 176 + a.channel, 0, a.bank >> 7);
      send(Kind::External, a.output, 176 + a.channel, 32, a.bank & 127);
      send(Kind::External, a.output, 192 + a.channel, a.program);
    }
    if (state_.sustain)
      pedalOn(a.output * 16 + a.channel);
  }
  void pedal(bool on) {
    if (state_.sustain == on)
      return;
    state_.sustain = on;
    send(Kind::Sustain, 0, 176, 64, on ? 127 : 0);
    if (on) {
      for (auto &a : p_.scene.parts)
        if (a.output >= 2)
          pedalOn(a.output * 16 + a.channel);
      for (int i = 0; i < sounding_; ++i) {
        Byte dest = voices_[i].sound >> 7;
        if (dest >= 32)
          pedalOn(dest);
      }
    } else {
      for (unsigned i = 0; i < pedalCount_; ++i)
        send(Kind::External, pedals_[i] >> 4, 176 + (pedals_[i] & 15), 64, 0);
      pedalCount_ = 0;
    }
  }
  void transmit(uint16_t sound, Byte v) {
    Byte dest = sound >> 7, n = sound & 127;
    if (dest >= 32)
      send(Kind::External, dest >> 4, (v ? 144 : 128) + (dest & 15), n, v);
    else
      send(dest == 8 ? Kind::Drum : Kind::Local, dest == 8 ? 0 : dest, v ? 144 : 128, n, v);
  }
  // Coalesce coincident keys on this surface before the graph. The original
  // input channel and contact id never enter the instrument stream.
  uint16_t start(int h, int n, Byte v, bool drum = false, bool local = false) {
    if (n < 0 || n > 127)
      return silent;
    auto &a = p_.scene.parts[h];
    Byte out = local ? 1 : a.output;
    Byte dest = out >= 2             ? out * 16 + (drum ? 9 : a.channel)
                : (drum || out == 1) ? 8
                                     : track(a.program);
    if (dest == 8 && (n < 27 || n > 87))
      return silent;
    uint16_t sound = dest * 128 + n;
    for (int i = 0; i < sounding_; ++i)
      if (voices_[i].sound == sound) {
        ++voices_[i].refs;
        if (dest == 0 || dest == 8)
          transmit(sound, v);
        return sound;
      }
    voices_[sounding_++] = {sound, 1};
    if (out >= 2 && !drum)
      setup(h);
    transmit(sound, v);
    return sound;
  }
  void stop(uint16_t &sound) {
    if (sound == silent)
      return;
    for (int i = 0; i < sounding_; ++i)
      if (voices_[i].sound == sound) {
        if (!--voices_[i].refs) {
          transmit(sound, 0);
          --sounding_;
          for (int j = i; j < sounding_; ++j)
            voices_[j] = voices_[j + 1];
        }
        break;
      }
    sound = silent;
  }
  void strike(int n, Byte v, int hand, bool local = false) {
    auto key = start(hand, n, v, true, local);
    stop(key);
    send(Kind::Flash, 0, 0, n, v);
  }

  bool allowed(const Scene &s) {
    if (!valid(s) || s.split <= p_.first || s.split >= p_.first + p_.count)
      return fail(Error::InvalidProfile);
    if (admit_ && !admit_(context_, s))
      return fail(Error::SceneDenied);
    return true;
  }
  void stopGates(int h) {
    for (unsigned i = 0; i < gateCount_[h]; ++i)
      stop(gates_[h][i]);
    gateCount_[h] = 0;
  }
  void leaveArp(int h) {
    stopGates(h);
    for (int i = 0; i < used_; ++i) {
      auto &k = keys_[i];
      if (k.hand != h || !k.is(Arpeggiated))
        continue;
      k.flags &= ~Arpeggiated;
      k.sound = start(h, k.pitch, k.velocity);
    }
    cursors_[h] = 0;
  }
  void commit(const Scene &s) {
    if (!allowed(s))
      return;
    p_.scene = s;
    for (int h = 0; h < 2; ++h)
      if (!s.parts[h].arp)
        leaveArp(h);
    setup(0);
    setup(1);
  }
  void preset(Byte i) {
    if (has(A::Store)) {
      p_.presets[i] = p_.scene;
      p_.saved |= 1u << i;
    } else if (p_.saved & (1u << i)) {
      Scene s = p_.presets[i];
      s.split = clamp(s.split, p_.first + 1, p_.first + p_.count - 1);
      commit(s);
    } else
      fail(Error::EmptyPreset);
  }
  void value(Byte digit) {
    Scene s = p_.scene;
    auto &a = s.parts[state_.hand];
    if (choosing() && digit < 12) {
      p_.scene.parts[state_.hand].scale = digit;
      return;
    }
    switch (auto select = selector(); select) {
    case A::Output:
      a.output = digit;
      break;
    case A::Channel:
      a.channel = digit;
      break;
    case A::BankLow:
      a.bank = (a.bank & ~15) + digit;
      break;
    case A::BankHigh: {
      auto &key = keys_[index(select)];
      key.high =
          key.digit == digit && now_ - key.at < ms(320) ? clamp(key.high + 16, 0, 1023) : digit;
      key.digit = digit;
      key.at = now_;
      a.bank = 16 * key.high + (a.bank & 15);
      break;
    }
    default:
      return;
    }
    if (allowed(s)) {
      p_.scene = s;
      setup(state_.hand);
    }
  }
  void program(int direction) {
    auto s = p_.scene;
    auto &a = s.parts[state_.hand];
    if (has(A::VoiceUp) && has(A::VoiceDown)) {
      a.program = 0;
      lastProgram_ = never;
    } else {
      if (lastProgram_ != never && now_ - lastProgram_ < ms(320) && quickHand_ == state_.hand &&
          quickSign_ == direction) {
        quickCount_ = clamp(quickCount_ + 1, 1, 10);
      } else {
        quickBase_ = a.program;
        quickCount_ = 1;
      }
      quickHand_ = state_.hand;
      quickSign_ = direction;
      lastProgram_ = now_;
      a.program =
          clamp(quickBase_ + direction * (quickCount_ == 1 ? 1 : 16 * (quickCount_ - 1)), 0, 127);
    }
    if (allowed(s)) {
      p_.scene = s;
      setup(state_.hand);
    } else
      lastProgram_ = never;
  }
  void command(Press &k) {
    auto what = k.role.action;
    auto i = k.role.index;
    auto &pulse = p_.pulse;
    auto &part = p_.scene.parts[state_.hand];
    if (what != A::VoiceDown && what != A::VoiceUp)
      lastProgram_ = never;
    switch (what) {
    case A::Lower:
    case A::Upper:
      state_.hand = what == A::Upper;
      if (has(A::Lower) && has(A::Upper))
        state_.latched = false;
      break;
    case A::Page:
      if (!has(A::Meter) && selector() == A::Play)
        state_.page = (state_.page + 1) % 6;
      break;
    case A::Preset:
      preset(i);
      break;
    case A::Value:
      value(i);
      break;
    case A::VoiceDown:
    case A::VoiceUp:
      program(what == A::VoiceUp ? 1 : -1);
      break;
    case A::ResetPitch:
      part.transpose = 0;
      break;
    case A::OctaveDown:
    case A::OctaveUp:
    case A::Down:
    case A::Up: {
      int amount = what == A::Up ? 1 : what == A::Down ? -1 : what == A::OctaveUp ? 12 : -12;
      part.transpose = clamp(part.transpose + amount, -48, 48);
      break;
    }
    case A::Arp:
      part.arp = !part.arp;
      if (!part.arp)
        leaveArp(state_.hand);
      else
        for (int j = 0; j < used_; ++j) {
          auto &held = keys_[j];
          if (held.hand == state_.hand && held.is(Musical) && !held.is(Escape) &&
              !held.is(Arpeggiated)) {
            stop(held.sound);
            held.flags |= Arpeggiated;
          }
        }
      cursors_[state_.hand] = 0;
      break;
    case A::Drums:
      state_.drums = !state_.drums;
      break;
    case A::KitDown:
    case A::KitUp:
      p_.drumBase = clamp(p_.drumBase + (what == A::KitUp ? 12 : -12), 27, 84);
      break;
    case A::Click:
      lastTap_ = never;
      break;
    case A::Meter:
      if (has(A::Click)) {
        keys_[index(A::Click)].flags |= Used;
        k.flags |= Used;
        Frame dt = now_ - lastTap_;
        if (lastTap_ != never && dt >= ms(250) && dt <= ms(2000))
          pulse.tempo = Byte((Frame(rate_) * 60 + dt / 2) / dt);
        lastTap_ = now_;
        p_.hasStored = 1;
        p_.stored = pulse;
      }
      break;
    case A::Tempo:
      keys_[index(A::Click)].flags |= Used;
      pulse.tempo = tempos[i];
      break;
    case A::Time: {
      keys_[index(A::Meter)].flags |= Used;
      pulse.count = 0;
      unsigned seen = 0;
      for (int j = 0; j < used_; ++j) {
        auto r = keys_[j].role;
        if (r.action == A::Time && !(seen & (1u << r.index))) {
          pulse.meters[pulse.count++] = r.index;
          seen |= 1u << r.index;
        }
      }
      step_ = 0;
      break;
    }
    case A::Accent:
      keys_[index(A::Meter)].flags |= Used;
      for (int j = 0; j < pulse.count; ++j) {
        int m = pulse.meters[j];
        if (i < beatsPerBar[m])
          pulse.accents[m] ^= 1u << i;
      }
      break;
    default:
      break;
    }
  }

  void runLoop(Byte i, Byte h, bool on) {
    if (on) {
      if (!(state_.loops & (1u << i)))
        loopOrder_[loopCount_++] = i;
      state_.loops |= 1u << i;
      loopHand_[i] = h;
    } else {
      state_.loops &= ~(1u << i);
      unsigned count = 0;
      for (unsigned j = 0; j < loopCount_; ++j)
        if (loopOrder_[j] != i)
          loopOrder_[count++] = loopOrder_[j];
      loopCount_ = count;
    }
  }
  void arm(Press &press) {
    press.flags |= Used;
    if (capture_.id != silent) {
      fail(Error::RecordingBusy);
      return;
    }
    capture_.id = press.id;
    capture_.start = never;
    capture_.full = false;
    capture_.take.count = 0;
    state_.recording = press.role;
  }
  void record(int n, Byte v) {
    if (capture_.full)
      return;
    if (capture_.start == never) {
      capture_.start = now_;
      capture_.root = n;
    }
    // Round to the nearest sixteenth, folding long takes into one bar.
    Frame unit = Frame(rate_) * 15;
    Frame span = (now_ - capture_.start) % (unit * p_.pulse.length());
    int step = ((span * p_.pulse.tempo + unit / 2) / unit) % p_.pulse.length();
    int key = state_.recording.action == A::Phrase ? n - capture_.root : n;
    if (!capture_.take.put(key, step, v)) {
      capture_.full = true;
      fail(Error::PatternFull);
    }
  }
  void finish(const Press &press) {
    Byte h = press.hand, i = press.role.index;
    bool phrase = press.role.action == A::Phrase;
    if (capture_.id == press.id) {
      capture_.id = silent;
      state_.recording = {};
      if (capture_.full || !capture_.take.count)
        return;
      if (phrase) {
        p_.arps[h][i] = capture_.take;
        p_.scene.parts[h].arp = 1;
      } else {
        p_.loops[i] = capture_.take;
        runLoop(i, h, true);
        step_ = 0;
        return;
      }
    } else if (press.is(Used))
      return;
    if (phrase) {
      p_.scene.parts[h].slot = i;
      cursors_[h] = 0;
    } else
      runLoop(i, h, !(state_.loops & (1u << i)));
  }

  int chord(int h, Byte *order = nullptr) const {
    int count = 0;
    for (int i = 0; i < used_; ++i)
      if (keys_[i].is(Arpeggiated) && keys_[i].hand == h) {
        if (!order)
          return 1;
        int j = count++;
        while (j && keys_[order[j - 1]].pitch > keys_[i].pitch) {
          order[j] = order[j - 1];
          --j;
        }
        order[j] = i;
      }
    return count;
  }
  void arp(int h) {
    Byte order[limit];
    int count = chord(h, order);
    if (!count)
      return;
    auto cursor = cursors_[h]++;
    int slot = p_.scene.parts[h].slot;
    const auto &pattern = p_.arps[h][slot];
    // Multiple chord tones can project to one pitch. Bound ownership
    // independently of the Cartesian product of recorded hits and keys.
    uint32_t seen[4]{};
    auto play = [&](const Press &k, int pitch, int v) {
      if (pitch >= 0 && pitch < 128) {
        const auto mask = 1u << (pitch % 32);
        auto &word = seen[pitch / 32];
        if (!(word & mask)) {
          word |= mask;
          auto sound = start(h, pitch, v);
          if (sound != silent)
            gates_[h][gateCount_[h]++] = sound;
        }
      }
      send(Kind::Pulse, 0, 0, k.note());
    };
    if (pattern.count) {
      int bar = p_.pulse.length(), pos = cursor % bar;
      for (int i = 0; i < pattern.count; ++i) {
        auto hit = pattern.hits[i];
        if (hit.step % bar != pos)
          continue;
        for (int j = 0; j < count; ++j) {
          const auto &k = keys_[order[j]];
          play(k, k.pitch + hit.key, clamp((k.velocity * hit.velocity + 63) / 127, 1, 127));
        }
      }
    } else {
      int i = cursor % count;
      if (slot == 1)
        i = count - i - 1;
      if (slot == 2 && count > 1) {
        int cycle = 2 * count - 2;
        i = cursor % cycle;
        if (i >= count)
          i = cycle - i;
      }
      const auto &k = keys_[order[i]];
      play(k, k.pitch + (slot == 3 && (cursor / count) % 2 ? 12 : 0), k.velocity);
    }
  }
  void tick() {
    auto &pulse = p_.pulse;
    if (phaseTempo_ != pulse.tempo) {
      phaseTempo_ = pulse.tempo;
      phase_ = 0;
    }
    Frame numerator = Frame(rate_) * 15 - phase_;
    Frame frames = (numerator + pulse.tempo - 1) / pulse.tempo;
    phase_ = unsigned(frames * pulse.tempo - numerator);
    next_ = now_ + frames;
    gateEnd_ = now_ + (Frame(rate_) * 54 + 5 * pulse.tempo - 1) / (5 * pulse.tempo);
    arp(0);
    arp(1);
    auto step = step_ % pulse.length();
    for (unsigned j = 0; j < loopCount_; ++j) {
      int slot = loopOrder_[j];
      const auto &pattern = p_.loops[slot];
      for (int k = 0; k < pattern.count; ++k) {
        auto x = pattern.hits[k];
        if (x.step % pulse.length() == int(step))
          strike(x.key, x.velocity, loopHand_[slot]);
      }
    }
    if (state_.click)
      for (int j = 0; j < pulse.count; ++j) {
        int m = pulse.meters[j];
        if (step_ % unitSteps[m])
          continue;
        unsigned beat = (step_ / unitSteps[m]) % beatsPerBar[m];
        bool accent = pulse.accents[m] & (1u << beat);
        strike(accent ? 34 : 33, accent ? 106 : 57, state_.hand, true);
      }
    ++step_;
    state_.step = int8_t(step);
    send(Kind::Step, 0, 0, Byte(step));
  }

  // Every deadline is serviced at its own audio frame, even when the
  // caller advances by a block. Idle frames need only one comparison.
  Frame deadline(const Press &k) const {
    if (k.is(Tapping))
      return k.at + ms(75);
    if (!k.is(Used) && (k.is(Escape) || k.role.action == A::Phrase || k.role.action == A::Beat))
      return k.at + ms(450);
    return never;
  }
  void erase(int i) {
    --used_;
    for (; i < used_; ++i)
      keys_[i] = keys_[i + 1];
  }
  void service() {
    for (int i = 0; i < used_;) {
      Press &k = keys_[i];
      if (deadline(k) <= now_) {
        if (k.is(Tapping)) {
          stop(k.sound);
          erase(i);
          continue;
        }
        if (k.is(Escape)) {
          k.flags |= Used;
          state_.latched = true;
          state_.page = 0;
        } else
          arm(k);
      }
      ++i;
    }
    if (gateEnd_ <= now_) {
      stopGates(0);
      stopGates(1);
      gateEnd_ = never;
    }
    if (state_.click || loopCount_ || chord(0) || chord(1)) {
      if (next_ == never || next_ <= now_)
        tick();
    } else {
      if (next_ != never)
        send(Kind::Step, 0, 0, 255);
      next_ = never;
      phase_ = 0;
      step_ = 0;
      state_.step = -1;
    }
    due_ = next_ < gateEnd_ ? next_ : gateEnd_;
    for (int i = 0; i < used_; ++i) {
      auto t = deadline(keys_[i]);
      if (t < due_)
        due_ = t;
    }
  }
  void release(uint16_t id, bool repeating = false) {
    auto ptr = findId(id);
    if (!ptr)
      return;
    if (ptr->is(Tapping) && !repeating)
      return;
    Press k = *ptr;
    erase(int(ptr - keys_));
    stop(k.sound);
    if (k.is(Escape) && !k.is(Used) && !repeating) {
      k.sound = start(1, k.pitch, k.velocity);
      k.at = now_;
      k.flags = Tapping;
      keys_[used_++] = k;
    }
    if (k.is(Arpeggiated) && !chord(k.hand)) {
      cursors_[k.hand] = 0;
      stopGates(k.hand);
    }
    if (k.role.action == A::Phrase || k.role.action == A::Beat)
      finish(k);
    if (k.role.action == A::Click && !k.is(Used) && now_ - k.at < ms(450))
      state_.click = !state_.click;
    if (k.role.action == A::Meter && !k.is(Used) && p_.hasStored && now_ - k.at >= ms(450))
      p_.pulse = p_.stored;
  }
  Press &add(uint16_t id, Role r, Byte v) {
    auto &k = keys_[used_++];
    k = {};
    k.id = id;
    k.at = now_;
    k.role = r;
    k.velocity = v;
    k.hand = state_.hand;
    return k;
  }
  void press(uint16_t id, Byte n, Byte v, Role r) {
    auto &k = add(id, r, v);
    if (r.action == A::Silent)
      return;
    if (r.action == A::Drum) {
      bool writing = state_.recording.action == A::Beat;
      if (writing)
        record(r.index, v);
      k.sound = start(writing ? findId(capture_.id)->hand : state_.hand, r.index, v, true);
      send(Kind::Flash, 0, 0, r.index, v);
    } else if (r.action != A::Play)
      command(k);
    else {
      k.hand = n >= p_.scene.split;
      const auto &part = p_.scene.parts[k.hand];
      k.flags = Musical;
      k.pitch = n + accidental(n) + part.transpose;
      if (p_.pedals < 2 && !editing() && n == p_.first + p_.count - 1)
        k.flags |= Escape;
      else if (state_.recording.action == A::Phrase) {
        record(k.pitch, v);
        k.sound = start(k.hand, k.pitch, v);
      } else if (part.arp)
        k.flags |= Arpeggiated;
      else
        k.sound = start(k.hand, k.pitch, v);
    }
  }
  void mirrorNote(Byte ch, Byte n, Byte v, Role r) {
    auto bit = uint16_t(1u << ch);
    if (v) {
      mirror_.note = n;
      mirror_.velocity = v;
      mirror_.channel = ch;
      held_[n] |= bit;
      sustained_[n] &= ~bit;
      if (r.action != A::Play && r.action != A::Drum && r.action != A::Silent)
        command_[n] |= bit;
      else
        command_[n] &= ~bit;
    } else {
      if ((held_[n] & bit) && !(command_[n] & bit) && mirror_.pedal[0])
        sustained_[n] |= bit;
      held_[n] &= ~bit;
      command_[n] &= ~bit;
    }
  }
  void cc(Byte n, Byte v, bool physical) {
    int index = n == p_.sustain ? 0 : n == p_.modifier ? 1 : n == p_.middle ? 2 : 3;
    if (index >= 3 || index >= p_.pedals)
      return;
    bool down = v >= 64;
    if (physical) {
      mirror_.pedal[index] = down;
      if (!index && !down)
        for (auto &m : sustained_)
          m = 0;
      if (!p_.enabled)
        return;
    }
    if (index == 0)
      pedal(down);
    if (index == 1)
      state_.modifier = down;
    if (index == 2) {
      if (p_.recordPedal && down && !state_.middle)
        send(Kind::Record, 0, 144, 93, 127);
      state_.middle = down;
    }
  }
  bool timeOK(Frame t) {
    error_ = Error::None;
    if (t > never / 2 || rate_ < 8000 || rate_ > 384000 || !sink_) {
      error_ = Error::BadInput;
      return false;
    }
    if (t < now_)
      return fail(Error::TimeReversed);
    return true;
  }

public:
  Surface(uint32_t rate, Sink sink, void *context = nullptr, Admit admit = nullptr)
      : rate_(rate), sink_(sink), context_(context), admit_(admit), attached_(!admit) {}
  Surface(const Surface &) = delete;
  Surface &operator=(const Surface &) = delete;
  const Profile &profile() const { return p_; }
  const State &state() const { return state_; }
  const Mirror &mirror() const { return mirror_; }
  Error error() const { return error_; }
  int sounding() const { return sounding_; }
  bool attached() const { return attached_; }
  Frame nextFrame() const { return due_; }
  static constexpr unsigned maxContacts = limit;
  static constexpr Byte track(Byte program) { return (program + (program >> 4)) % 8; }

  Key key(int n) const {
    static constexpr uint32_t colors[] = {0xfa918f, 0xffb76a, 0x80eaca, 0x949afa,
                                          0x83d7fd, 0xeaa2ee, 0xf7da8d, 0xadd9a5};
    Key k;
    k.role = role(n);
    if (n < 0 || n >= 128)
      return k;
    k.held = held_[n] != 0;
    k.sustained = !k.held && sustained_[n] != 0;
    if (!inRange(n))
      return k;
    for (int i = 0; i < used_; ++i) {
      auto &contact = keys_[i];
      if (contact.id >= 2048 && contact.id < 32768 && !contact.is(Tapping) && contact.note() == n)
        k.touched = true;
    }
    k.shift = accidental(n);
    k.selected = selected(k.role);
    auto a = k.role.action;
    k.recording = capture_.id != silent && a == state_.recording.action &&
                  k.role.index == state_.recording.index;
    if (!p_.lights)
      return k;
    if (a == A::Play)
      k.rgb = k.shift ? 0xffda38 : colors[track(p_.scene.parts[n >= p_.scene.split].program)];
    else if (a == A::Drum)
      k.rgb = colors[k.role.index % 8];
    else if (a != A::Silent)
      k.rgb = 0xff936b;
    if (k.selected)
      k.rgb = 0xffda38;
    if (k.recording)
      k.rgb = 0xff3758;
    return k;
  }
  bool advance(Frame t) {
    if (!timeOK(t))
      return false;
    while (due_ <= t) {
      now_ = due_;
      service();
    }
    now_ = t;
    return error_ == Error::None;
  }
  // Emergency operations cancel pending starts. They never turn a half-held
  // pattern key into a tap, or replay missed ticks after disconnection.
  bool reset(Frame t) {
    if (!timeOK(t))
      return false;
    now_ = t;
    for (int i = 0; i < sounding_; ++i)
      transmit(voices_[i].sound, 0);
    sounding_ = 0;
    pedal(false);
    for (auto &row : patches_)
      for (auto &x : row)
        x = 0;
    for (int i = 0; i < 128; ++i)
      held_[i] = sustained_[i] = command_[i] = 0;
    mirror_ = {};
    const auto hand = state_.hand, page = state_.page;
    state_ = {};
    state_.hand = hand;
    state_.page = page;
    used_ = loopCount_ = gateCount_[0] = gateCount_[1] = 0;
    step_ = cursors_[0] = cursors_[1] = phase_ = 0;
    lastProgram_ = lastTap_ = due_ = gateEnd_ = next_ = never;
    capture_.id = silent;
    return true;
  }
  bool detach(Frame t) {
    if (!reset(t))
      return false;
    attached_ = false;
    return true;
  }
  bool attach(Frame t, const Profile &p) { return attach(t, p.device, p); }
  bool attach(Frame t, Device id, const Profile &p) {
    if (!timeOK(t))
      return false;
    if (id != p.device)
      return fail(Error::WrongDevice);
    if (!valid(p))
      return fail(Error::InvalidProfile);
    if (admit_ && !admit_(context_, p.scene))
      return fail(Error::SceneDenied);
    reset(t);
    state_ = {};
    p_ = p;
    attached_ = true;
    return true;
  }
  bool apply(Frame t, const Scene &scene) {
    if (!advance(t))
      return false;
    if (!attached_)
      return fail(Error::Inactive);
    lastProgram_ = never;
    commit(scene);
    service();
    return error_ == Error::None;
  }
  bool latch(Frame t, bool on) {
    if (!advance(t))
      return false;
    if (!attached_)
      return fail(Error::Inactive);
    state_.latched = on;
    return true;
  }
  void lights(bool on) { p_.lights = on; }
  bool sustain(Frame t, bool on) {
    if (!advance(t))
      return false;
    if (!attached_)
      return fail(Error::Inactive);
    pedal(on);
    return true;
  }
  // The direct controls exposed beside Pocket's keybed. Other chart
  // commands use input() on the physical or touch keyboard.
  bool control(Frame t, Role r, bool down) {
    advance(t);
    if (now_ != t || error_ == Error::BadInput)
      return false;
    if (!attached_)
      return fail(Error::Inactive);
    switch (r.action) {
    case A::Lower:
    case A::Upper:
    case A::Arp:
    case A::Click:
    case A::Meter:
    case A::Drums:
      if (r.index)
        return fail(Error::BadInput);
      break;
    case A::Phrase:
      if (r.index >= 4)
        return fail(Error::BadInput);
      break;
    case A::Beat:
      if (r.index >= 5)
        return fail(Error::BadInput);
      break;
    default:
      return fail(Error::BadInput);
    }
    uint16_t id = 0x8000 + Byte(r.action) * 8 + r.index;
    if (!down)
      release(id);
    else if (!findId(id)) {
      if (used_ == limit)
        return fail(Error::ContactsFull);
      if (r.action == A::Beat)
        r = rhythm(r.index + 1);
      command(add(id, r, 0));
    }
    service();
    return error_ == Error::None;
  }
  // Physical and emulated inputs share this boundary. Source 0 uses the
  // profile's mirror/play setting; sources 1..15 are independent local keys.
  bool input(Frame t, Byte status, Byte n, Byte v, Byte source = 0) {
    if (!timeOK(t))
      return false;
    if (!attached_)
      return fail(Error::Inactive);
    Byte kind = status & 240, ch = status & 15;
    if (source > 15 || n > 127 || v > 127 || (kind != 128 && kind != 144 && kind != 176))
      return fail(Error::BadInput);
    if (kind == 176 && (n == 120 || n == 123))
      return reset(t);
    advance(t);
    if (kind == 176)
      cc(n, v, !source);
    else {
      uint16_t id = source * 2048 + ch * 128 + n;
      bool play = source || p_.enabled;
      bool attack = kind == 144 && v;
      bool use = play && inRange(n);
      if (use)
        release(id, attack);
      Role r = use && attack ? role(n) : Role{};
      if (!source)
        mirrorNote(ch, n, attack ? v : 0, r);
      if (use && attack) {
        if (used_ == limit)
          return fail(Error::ContactsFull);
        press(id, n, v, r);
      }
    }
    service();
    return error_ == Error::None;
  }
};
} // namespace p85
