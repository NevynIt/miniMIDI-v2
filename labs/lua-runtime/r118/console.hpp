// R118. One owner alongside APC Live. No transport, storage or Lua in this adapter.
#pragma once
#include "music.hpp"
#include "rack.hpp"
#include <cstring>

namespace r118 {
using r117::Code;
using r117::u16;
using r117::u32;
using r117::u8;
namespace wire = r117::wire;
using wire::crc;
using wire::get;
using wire::pair;
using wire::put;
using wire::shortAt;
constexpr unsigned maxLine = 71, cells = 32, chunk = 16;
constexpr u32 horizon = 8000, partialLimit = 1000;
struct Command {
  char op{};
  u16 tag{};
  u8 n{}, data[30]{};
};
struct Reply {
  // Largest payload is revision + 64 phrase bytes. Reserve one byte for LF.
  char line[156]{};
  unsigned n{};
  void make(const Command &cmd, Code status, const u8 *p = nullptr, unsigned len = 0) {
    u8 raw[74]{};
    raw[0] = cmd.op;
    pair(raw + 1, cmd.tag);
    raw[3] = u8(status);
    if (len > 68) {
      len = 0;
      raw[3] = u8(Code::invalid);
    }
    if (len) std::memcpy(raw + 4, p, len);
    pair(raw + 4 + len, crc(raw, len + 4));
    line[0] = 'M';
    line[1] = '1';
    line[2] = cmd.op;
    n = 3;
    constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned i = 1; i < 6 + len; i++) {
      line[n++] = hex[raw[i] >> 4];
      line[n++] = hex[raw[i] & 15];
    }
    line[n++] = '\n';
    line[n] = 0;
  }
};
inline int digit(char ch) {
  return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
}
// Call on a complete untruncated line. Reserved traffic can never fall through
// to the native maintenance parser, even on checksum, size or syntax errors.
inline bool reserved(const char *s, unsigned n) {
  return n >= 2 && s[0] == 'M' && s[1] == '1';
}
inline bool decode(const char *s, unsigned n, Command &cmd) {
  if (!reserved(s, n) || n < 11 || n > maxLine || !(n & 1) || s[2] < 'A' || s[2] > 'Z') return false;
  u8 raw[35];
  raw[0] = s[2];
  unsigned count = 1;
  for (unsigned i = 3; i < n; i += 2) {
    int a = digit(s[i]), b = digit(s[i + 1]);
    if ((a | b) < 0) return false;
    raw[count++] = u8((a << 4) | b);
  }
  if (crc(raw, count - 2) != shortAt(raw + count - 2)) return false;
  cmd.op = s[2];
  cmd.tag = shortAt(raw + 1);
  cmd.n = count - 5;
  std::memcpy(cmd.data, raw + 3, cmd.n);
  return true;
}
struct Line {
  char text[maxLine + 1]{};
  unsigned n{};
  bool bad{};
  enum Event { more, legacy, musical, invalid };
  void clear() {
    n = 0;
    bad = false;
  }
  Event feed(char c, Command &out) {
    if (c != '\r' && c != '\n') {
      if (c < 32 || c > 126 || n == maxLine)
        bad = true;
      else
        text[n++] = c;
      return more;
    }
    text[n] = 0;
    Event e = bad                    ? invalid
              : !n                   ? more
              : !reserved(text, n)   ? legacy
              : decode(text, n, out) ? musical
                                     : invalid;
    clear();
    return e;
  }
};
struct Receipt {
  u32 id{}, base{}, due{}, at{}, revision{};
  u16 digest{};
  char op{};
  u8 track{}, field{};
  Code code = Code::ok;
};
inline u8 &parameter(live::Strip &s, u8 field) {
  switch (field) {
  case 0:
    return s.tone;
  case 1:
    return s.volume;
  case 2:
    return s.pan;
  case 3:
    return s.x;
  default:
    return s.y;
  }
}
class Console {
  live::Music &music;
  r117::Rack &rack;
  u32 link = 0, now = 0, rev = 1, applied = 0;
  Receipt last{};
  u8 key[20]{}, size = 0, mask = 0;
  u8 draft[64]{};
  bool collecting = false, lightLive = false;
  u32 expiry = 0;
  r117::Cue proposal{};
  static bool waiting(Code c) { return c == Code::waiting || c == Code::ready; }
  Code finish(Code code) {
    last.code = code;
    if (!waiting(code)) collecting = false;
    if (code == Code::applied) {
      last.at = now;
      ++applied;
    }
    last.revision = last.op == 'F' ? rack.read().revision : rev;
    return code;
  }
  Code publish() {
    if (rev != last.base) return finish(Code::stale);
    if (music.recording || music.seq.transport().recorder == last.track) return finish(Code::busy);
    auto t = last.track, s = last.field;
    // A one-cell change is common on a running instrument. Keep every other ID
    // and existing scheduled release. Erasing a row still needs a reindex.
    auto &steps = music.song.clip[t][s].steps;
    unsigned edits = 0, pos = 0;
    for (unsigned i = 0; i < cells; ++i) {
      if (draft[2 * i] != steps[i].key || draft[2 * i + 1] != steps[i].vel) {
        ++edits;
        pos = i;
      }
    }
    if (!edits) {
      ++rev;
      return finish(Code::applied);
    }
    if (edits == 1 && draft[2 * pos + 1]) {
      auto &id = music.ids[t][s][pos];
      live::Step hit{draft[2 * pos], draft[2 * pos + 1]};
      mini::Event note{pos * mini::step, live::Music::gate(t), mini::Midi::note(hit.key, hit.vel, t, s)};
      auto result = id ? music.seq.update(id, note) : music.seq.add({t, s}, note);
      if (!result) return finish(id ? Code::stale : Code::ram);
      if (!id) id = result.id;
      steps[pos] = hit;
      ++rev;
      return finish(Code::applied);
    }
    // The R105 link has only 39 us measured slack in its heaviest prior
    // concert block. Keep full compaction off that particular live path.
    if (lightLive && music.seq.transport().playing) return finish(Code::cpu);
    // Stock Live owns all rows on this clip. Preflight *before* a single
    // prune. Each new gated cell needs exactly one row. Other clips survive.
    int count = music.seq.rows();
    for (unsigned i = 0; i < cells; ++i) {
      count += draft[2 * i + 1] != 0;
      count -= music.ids[t][s][i] != 0;
    }
    if (count > mini::maxRows) return finish(Code::ram);
    if (!music.seq.clear({t, s})) return finish(Code::busy);
    for (unsigned i = 0; i < cells; ++i) {
      music.ids[t][s][i] = 0;
      music.song.clip[t][s].steps[i] = {draft[2 * i], draft[2 * i + 1]};
      if (draft[2 * i + 1]) music.sync(t, s, i);
    }
    ++rev;
    return finish(Code::applied);
  }
  Code start(const Command &c, const r117::Fit *fit) {
    const u8 *p = c.data;
    const u32 id = get(p + 4), base = get(p + 8);
    if (!id || id < last.id) return Code::stale;
    if (id == last.id)
      return c.op == last.op && size == c.n && !std::memcmp(key, p, size) ? last.code : Code::conflict;
    if (waiting(last.code)) return Code::busy;
    last = {};
    last.id = id;
    last.base = base;
    last.op = c.op;
    size = c.n;
    std::memcpy(key, p, size);
    if (music.panic || rack.muted()) return finish(Code::panic);
    if (c.op != 'F' && (base != rev || rev == UINT32_MAX)) return finish(Code::stale);
    if (c.op == 'T') {
      last.track = p[12];
      last.field = p[13];
      if (p[12] >= 8 || p[13] >= 5 || p[14] > 127) return finish(Code::invalid);
      parameter(music.song.strip[p[12]], p[13]) = p[14];
      ++rev;
      return finish(Code::applied);
    }
    last.due = get(p + 12);
    if (last.due <= now || last.due - now > horizon) return finish(Code::late);
    if (c.op == 'F') {
      const auto &s = rack.read();
      last.field = p[16];
      if (!fit) return finish(Code::unavailable);
      if (p[16] > 2) return finish(Code::invalid);
      u8 bytes[wire::stateBytes];
      if (wire::encode(bytes, s) != shortAt(p + 17) || base != s.revision) return finish(Code::stale);
      if (s.request == UINT32_MAX) return finish(Code::stale);
      auto plan = s.live;
      plan.parts = s.eligible & ~r117::C;
      if (p[16] < 2) {
        plan.parts |= r117::C;
        plan.room = p[16];
      }
      proposal = {s.request + 1, base, last.due, s.boot, plan};
      return finish(rack.stage(proposal, now, *fit));
    }
    last.track = p[16];
    last.field = p[17];
    last.digest = shortAt(p + 18);
    if (!last.track || last.track >= 8 || last.field >= 5) return finish(Code::invalid);
    collecting = true;
    mask = 0;
    expiry = now + partialLimit;
    return finish(Code::waiting);
  }
  Code part(const Command &c) {
    const u8 *p = c.data;
    if (!last.id || get(p + 4) != last.id || last.op != 'P') return Code::stale;
    if (!collecting) return c.op == 'C' ? last.code : Code::stale;
    if (c.op == 'D') {
      if (p[8] >= 4) return finish(Code::invalid);
      const u8 bit = u8(1u << p[8]);
      u8 *dest = draft + chunk * p[8];
      const u8 *src = p + 9;
      if (mask & bit) return std::memcmp(dest, src, chunk) ? finish(Code::conflict) : last.code;
      for (unsigned j = 0; j < chunk; j += 2)
        if ((src[j] | src[j + 1]) > 127 || (!src[j + 1] && src[j])) return finish(Code::invalid);
      std::memcpy(dest, src, chunk);
      mask |= bit;
      return last.code;
    }
    if (mask != 15) return finish(Code::missing);
    if (crc(draft, 64) != last.digest) return finish(Code::invalid);
    collecting = false;
    return finish(Code::ready);
  }

public:
  Console(live::Music &m, r117::Rack &r, bool smallLive = false)
      : music(m), rack(r), lightLive(smallLive) {}
  // Supply a fresh nonzero link generation on every attach. Zero retires it.
  void session(u32 generation) {
    if (generation != link && collecting) finish(Code::missing);
    link = generation;
  }
  // Also call for accepted panel or other writers' changes to clips/strips.
  void changed() {
    if (rev != UINT32_MAX) ++rev;
  }
  u32 revision() const { return rev; }
  const Receipt &receipt() const { return last; }
  const r117::Cue &cue() const { return proposal; }
  // Once per 48-frame block, AFTER native Panic, panel edits and Rack::begin,
  // BEFORE the next musical render. The caller owns votes and transport.
  void begin(u32 block) {
    now = block;
    if (!waiting(last.code)) return;
    if (music.panic || rack.muted()) {
      finish(Code::panic);
      return;
    }
    if (last.op == 'F') {
      const auto &s = rack.read();
      finish(s.request == proposal.id ? s.result : Code::conflict);
      return;
    }
    if (collecting) {
      if (now >= last.due || int32_t(now - expiry) >= 0) finish(Code::missing);
    } else if (now == last.due)
      publish();
    else if (now > last.due)
      finish(Code::late);
  }
  template <class Response>
  Code handle(const Command &c, Response &reply, const r117::Fit *fit = nullptr) {
    u8 out[68]{};
    auto done = [&](Code code, unsigned n = 0) {
      reply.make(c, code, out, n);
      return code;
    };
    if (!link) return done(Code::unavailable);
    if (c.op == 'H' && !c.n) {
      put(out, link);
      put(out + 4, rack.read().boot.id[0]);
      put(out + 8, now);
      put(out + 12, rev);
      put(out + 16, last.id);
      auto state = music.seq.transport();
      out[20] = state.playing;
      out[21] = music.panic || rack.muted();
      out[22] = 8;
      out[23] = cells;
      put(out + 24, state.milliBpm);
      return done(Code::ok, 28);
    }
    auto p = c.data;
    if (c.n < 4 || get(p) != link) return done(Code::stale);
    if (c.op == 'R' && c.n == 4) {
      put(out, last.id);
      put(out + 4, last.base);
      put(out + 8, last.due);
      put(out + 12, last.at);
      put(out + 16, last.revision);
      pair(out + 20, last.digest);
      out[22] = last.op;
      out[23] = last.track;
      out[24] = last.field;
      out[25] = u8(last.code);
      put(out + 26, applied);
      put(out + 30, now);
      return done(Code::ok, 34);
    }
    if (c.op == 'G' && c.n == 4) {
      u8 bytes[wire::stateBytes];
      wire::encode(bytes, rack.read());
      std::memcpy(out, bytes, sizeof bytes);
      return done(Code::ok, sizeof bytes);
    }
    if ((c.op == 'I' || c.op == 'Q') && c.n == 6) {
      u8 t = p[4], s = p[5];
      if (t >= 8 || s >= 5) return done(Code::invalid);
      put(out, rev);
      if (c.op == 'Q') {
        if (!t) return done(Code::invalid);
        for (unsigned i = 0; i < cells; i++) {
          auto a = music.song.clip[t][s].steps[i];
          out[4 + 2 * i] = a.key;
          out[5 + 2 * i] = a.vel;
        }
        return done(Code::ok, 68);
      }
      auto &v = music.song.strip[t];
      out[4] = v.program;
      for (u8 i = 0; i < 5; i++)
        out[5 + i] = parameter(v, i);
      out[10] = v.attack;
      out[11] = v.release;
      out[12] = v.mute;
      out[13] = v.solo;
      out[14] = music.song.slot[t];
      out[15] = music.song.stopped[t];
      return done(Code::ok, 16);
    }
    if ((c.op == 'P' && c.n == 20) || (c.op == 'T' && c.n == 15) || (c.op == 'F' && c.n == 19))
      return done(start(c, fit));
    if ((c.op == 'D' && c.n == 25) || (c.op == 'C' && c.n == 8)) return done(part(c));
    return done(Code::invalid);
  }
};
} // namespace r118
