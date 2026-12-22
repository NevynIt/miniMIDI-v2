#pragma once
// Included by reader.hpp. A bounded streaming subset of Decent Sampler XML.
// No DOM, filesystem searches, URI resolution, scripts or external entities.
namespace r134::detail {
struct DS {
  Job &j;
  unsigned pos = 0, depth = 0;
  bool root = false;
  enum Tag { ignored, doc, groups, group, sample };
  struct Element {
    char name[48];
    Tag tag;
  };
  Element stack[20];
  enum Field {
    rootNote,
    loNote,
    hiNote,
    loVel,
    hiVel,
    start,
    end,
    loopStart,
    loopEnd,
    loopEnabled,
    loopDuringRelease,
    seqMode,
    seqLength,
    seqPosition,
    trigger,
    attack,
    decay,
    sustain,
    release,
    ampEnvAttack,
    ampEnvDecay,
    ampEnvSustain,
    ampEnvRelease,
    pan,
    tuning,
    groupTuning,
    globalTuning,
    volume,
    loopCrossfade,
    path,
    fields
  };
  struct Map {
    uint32_t set;
    double v[fields];
    double get(Field id, double def = 0) const {
      return (set >> id) & 1 ? v[id] : def;
    }
  };
  Map maps[3];

  bool wave(unsigned id) {
    if (!j.riff(id, false))
      return false;
    Range f = j.part[fmt], d = j.part[data], l = j.part[smpl];
    uint8_t h[60];
    if (f.size < 16 || !d.size ||
        !j.get(id, f.at, h, std::min<unsigned>(f.size, 40u)))
      return j.fail();
    unsigned kind = u16(h), ch = u16(h + 2), bits = u16(h + 14);
    static constexpr uint8_t pcm[] = {1,   0, 0, 0,   0, 0,  16,  0,
                                      128, 0, 0, 170, 0, 56, 155, 113};
    if ((kind != 1 && !(kind == 65534 && f.size >= 40 && u16(h + 16) >= 22 &&
                        u16(h + 18) == bits && !memcmp(h + 24, pcm, 16))) ||
        (ch != 1 && ch != 2) || (bits != 16 && bits != 24))
      return j.fail(Error::unsupported);
    unsigned stride = ch * (bits / 8), rate = u32(h + 4);
    if (!rate || rate > 192000 || u16(h + 12) != stride || d.size % stride)
      return j.fail();
    Wave &w = j.loose.wave[id];
    w = {d.at, d.size / stride, rate, 0, 0, uint8_t(ch), uint8_t(bits)};
    if (l.size >= 60) {
      if (!j.get(id, l.at, h, 60))
        return false;
      if (u32(h + 28)) {
        if (u32(h + 40) || u32(h + 44) > u32(h + 48) || u32(h + 48) >= w.frames)
          j.s->warnings |= loop;
        else {
          w.begin = u32(h + 44);
          w.end = u32(h + 48) + 1;
        }
      }
    }
    return true;
  }
  bool resolve(const char *p) {
    if (!*p || *p == '/' || *p == '\\')
      return j.fail(Error::path);
    const char *last = strrchr(j.path, '/');
    unsigned n = last ? last - j.path : 0;
    memcpy(j.loose.ref, j.path, n);
    while (*p) {
      unsigned k = strcspn(p, "/\\");
      if (k == 2 && !memcmp(p, "..", 2)) {
        if (!n)
          return j.fail(Error::path);
        while (n && j.loose.ref[n - 1] != '/')
          --n;
        if (n)
          --n;
      } else if (k && !(k == 1 && *p == '.')) {
        if (n + !!n + k >= Path)
          return j.fail(Error::path);
        if (n)
          j.loose.ref[n++] = '/';
        memcpy(j.loose.ref + n, p, k);
        n += k;
      }
      p += k;
      if (*p)
        ++p;
    }
    j.loose.ref[n] = 0;
    return validPath(j.loose.ref) || j.fail(Error::path);
  }
  bool emit(const Map &m) {
    if (!*j.loose.ref)
      return j.fail(Error::missing);
    if (!suffix(j.loose.ref, ".wav") || m.get(trigger) > 1 ||
        m.get(seqMode) > 2) {
      j.s->warnings |= attribute | reduced;
      return true;
    }
    Region z{};
    z.root = m.get(rootNote, 60);
    z.lo = m.get(loNote, z.root);
    z.hi = m.get(hiNote, z.root);
    z.low = m.get(loVel);
    z.high = m.get(hiVel, 127);
    if (z.lo > z.hi || z.low > z.high)
      return j.fail();
    if (!j.window(z))
      return true;
    unsigned id;
    unsigned prior = j.count;
    if (!j.add(j.loose.ref, id) || (prior == id && !wave(id)))
      return false;
    const Wave &w = j.loose.wave[id];
    uint32_t a = m.get(start), b = m.get(end, w.frames - 1) + 1;
    if (a >= b || b > w.frames)
      return j.fail();
    z.file = id;
    if (w.bits == 24)
      j.s->warnings |= precision;
    z.bits = w.bits;
    z.channels = w.channels;
    z.rate = w.rate;
    z.offset = w.offset + a * z.stride();
    z.frames = b - a;
    z.link = 65535;
    z.trigger = int(m.get(trigger)) | (m.get(seqMode) == 2 ? 2 : 0);
    z.position = m.get(seqMode) ? m.get(seqPosition, 1) : 1;
    z.length = m.get(seqMode) ? m.get(seqLength) : 1;
    if (m.get(loopEnabled, w.end != 0) != 0) {
      uint32_t left = m.get(loopStart, w.end ? w.begin : a);
      uint32_t right = m.get(loopEnd, (w.end ? w.end : b) - 1) + 1;
      if (left < a || right > b || left >= right)
        return j.fail();
      z.loop = m.get(loopDuringRelease, 1) ? 1 : 3;
      z.begin = left - a;
      z.end = right - a;
    }
    auto cents = roundJS(
        100 * (m.get(tuning) + m.get(groupTuning) + m.get(globalTuning)));
    return j.push(z, cents, m.get(volume, 1), m.get(pan) / 100,
                  m.get(ampEnvAttack, m.get(attack, .001)),
                  m.get(ampEnvDecay, m.get(decay, .001)),
                  m.get(ampEnvSustain, m.get(sustain, 1)),
                  m.get(ampEnvRelease, m.get(release, .1)));
  }
  // Avoid a libc floating point scanner and its locale/heap dependency.
  bool number(const char *p, double &out) {
    while (white(*p))
      ++p;
    bool neg = *p == '-';
    if (neg || *p == '+')
      ++p;
    bool dot = false, any = false;
    double n = 0, scale = 1;
    for (; *p; ++p) {
      if (*p == '.' && !dot) {
        dot = true;
        continue;
      }
      if (*p < '0' || *p > '9')
        break;
      any = true;
      n = n * 10 + (*p - '0');
      if (dot)
        scale *= 10;
    }
    if (*p == 'e' || *p == 'E') {
      ++p;
      bool small = *p == '-';
      if (small || *p == '+')
        ++p;
      if (*p < '0' || *p > '9')
        return false;
      unsigned exp = 0;
      while (*p >= '0' && *p <= '9') {
        exp = exp * 10 + (*p++ - '0');
        if (exp > 30)
          return false;
      }
      while (exp--)
        (small ? scale : n) *= 10;
    }
    while (white(*p))
      ++p;
    out = (neg ? -n : n) / scale;
    return !*p && any && std::isfinite(out) && std::abs(out) < UINT32_MAX;
  }
  bool apply(Map &m, const char *k, uint32_t &seen) {
    static constexpr const char *keys[] = {"rootNote",
                                           "loNote",
                                           "hiNote",
                                           "loVel",
                                           "hiVel",
                                           "start",
                                           "end",
                                           "loopStart",
                                           "loopEnd",
                                           "loopEnabled",
                                           "loopDuringRelease",
                                           "seqMode",
                                           "seqLength",
                                           "seqPosition",
                                           "trigger",
                                           "attack",
                                           "decay",
                                           "sustain",
                                           "release",
                                           "ampEnvAttack",
                                           "ampEnvDecay",
                                           "ampEnvSustain",
                                           "ampEnvRelease",
                                           "pan",
                                           "tuning",
                                           "groupTuning",
                                           "globalTuning",
                                           "volume",
                                           "loopCrossfade",
                                           "path"};
    unsigned id = 0;
    while (id < fields && strcmp(keys[id], k))
      ++id;
    if (id == fields) {
      j.s->warnings |= attribute;
      return true;
    }
    uint32_t bit = 1u << id;
    if (seen & bit)
      return j.fail();
    seen |= bit;
    char *v = j.loose.value;
    if (id == path)
      return resolve(v);
    double n;
    if (id == loopEnabled || id == loopDuringRelease) {
      if (!strcmp(v, "true"))
        n = 1;
      else if (!strcmp(v, "false"))
        n = 0;
      else
        return j.fail(Error::unsupported);
    } else if (id == seqMode)
      n = !strcmp(v, "always")        ? 0
          : !strcmp(v, "round_robin") ? 1
          : !strcmp(v, "random")      ? 2
                                      : 3;
    else if (id == trigger)
      n = !strcmp(v, "attack") ? 0 : !strcmp(v, "release") ? 1 : 2;
    else {
      bool logarithmic = id == volume && suffix(v, "db");
      if (logarithmic)
        v[strlen(v) - 2] = 0;
      if (!number(v, n))
        return j.fail();
      if ((id <= loopEnd || id == seqLength || id == seqPosition) &&
          (n < 0 || std::floor(n) != n ||
           n > (id <= hiVel     ? 127
                : id <= loopEnd ? UINT32_MAX - 1
                                : 255)))
        return j.fail();
      if (id >= tuning && id <= globalTuning && std::abs(n) > 1000)
        return j.fail();
      if (id == loopCrossfade && n)
        j.s->warnings |= loop;
      if (id == volume) {
        if (std::abs(n) > 1000)
          return j.fail();
        n = m.get(volume, 1) * (logarithmic ? db(n) : n);
      }
    }
    m.v[id] = n;
    m.set |= bit;
    return true;
  }
  char peek() {
    char c = 0;
    if (pos == j.source.size || j.error != Error::ok)
      return 0;
    if (!j.get(0, pos, &c, 1))
      return 0;
    if (uint8_t(c) < 32 && !white(c)) {
      j.fail();
      return 0;
    }
    return c;
  }
  bool take(char c) {
    if (peek() != c)
      return false;
    ++pos;
    return true;
  }
  void space() {
    while (white(peek()))
      ++pos;
  }
  bool token(char *s) {
    unsigned n = 0;
    for (char c; (c = peek()); ++pos) {
      if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
            c == ':' ||
            (n && (c == '-' || c == '.' || (c >= '0' && c <= '9')))))
        break;
      if (n == 47)
        return j.fail(Error::limit);
      s[n++] = c;
    }
    s[n] = 0;
    return n != 0 || j.fail();
  }
  bool entity(unsigned &n) {
    char esc[12]{};
    unsigned k = 0;
    while (!take(';')) {
      if (k == sizeof(esc) - 1 || !(esc[k++] = peek()))
        return j.fail();
      ++pos;
    }
    unsigned v = 0;
    if (!strcmp(esc, "amp"))
      v = '&';
    else if (!strcmp(esc, "quot"))
      v = '"';
    else if (!strcmp(esc, "apos"))
      v = '\'';
    else if (!strcmp(esc, "lt"))
      v = '<';
    else if (!strcmp(esc, "gt"))
      v = '>';
    else if (*esc == '#') {
      unsigned base = esc[1] == 'x' ? 16 : 10;
      for (unsigned i = base == 16 ? 2 : 1; i < k; ++i) {
        char c = esc[i];
        unsigned d = c >= '0' && c <= '9'   ? c - '0'
                     : c >= 'a' && c <= 'f' ? c - 'a' + 10
                     : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                            : 16;
        if (d >= base || v > 0x10ffff / base)
          return j.fail();
        v = v * base + d;
      }
    } else
      return j.fail(Error::unsupported);
    if (v < 32 || v > 0x10ffff || (v >= 0xd800 && v <= 0xdfff))
      return j.fail();
    unsigned bytes = v < 128 ? 1 : v < 2048 ? 2 : v < 65536 ? 3 : 4;
    if (n + bytes >= Path)
      return j.fail(Error::limit);
    for (unsigned i = bytes - 1; i; --i) {
      j.loose.value[n + i] = char(128 | (v & 63));
      v >>= 6;
    }
    j.loose.value[n] = char((bytes == 1   ? 0
                             : bytes == 2 ? 192
                             : bytes == 3 ? 224
                                          : 240) |
                            v);
    n += bytes;
    return true;
  }
  bool quoted(bool keep) {
    char q = peek();
    if (q != '\'' && q != '"')
      return j.fail();
    ++pos;
    unsigned n = 0;
    while (!take(q)) {
      char c = peek();
      if (!c || c == '<')
        return j.fail();
      ++pos;
      if (!keep)
        continue;
      if (c == '&') {
        if (!entity(n))
          return false;
      } else if (n + 1 < Path)
        j.loose.value[n++] = c;
      else
        return j.fail(Error::limit);
    }
    j.loose.value[n] = 0;
    return true;
  }
  bool open() {
    if (depth == sizeof(stack) / sizeof(*stack))
      return j.fail(Error::limit);
    Element &e = stack[depth];
    if (!token(e.name))
      return false;
    e.tag = ignored;
    if (!depth) {
      if (root || strcmp(e.name, "DecentSampler"))
        return j.fail();
      root = true;
      e.tag = doc;
    } else {
      auto parent = stack[depth - 1].tag;
      if (parent == doc && !strcmp(e.name, "groups"))
        e.tag = groups;
      else if (parent == groups && !strcmp(e.name, "group"))
        e.tag = group;
      else if (parent == group && !strcmp(e.name, "sample"))
        e.tag = sample;
      else
        j.s->warnings |= effects;
    }
    Map *map = nullptr;
    if (e.tag >= groups) {
      map = maps + (e.tag - groups);
      if (e.tag == groups)
        *map = {};
      else
        *map = *(map - 1);
      j.loose.ref[0] = 0;
    }
    uint32_t seen = 0;
    for (;;) {
      unsigned before = pos;
      space();
      bool solo = take('/');
      if (take('>')) {
        if (e.tag == sample && !emit(*map))
          return false;
        if (!solo)
          ++depth;
        return true;
      }
      char key[48];
      if (solo || before == pos || !token(key))
        return j.fail();
      space();
      if (!take('='))
        return j.fail();
      space();
      if (!quoted(map != nullptr) || (map && !apply(*map, key, seen)))
        return false;
    }
  }
  bool skip(const char *end) {
    unsigned n = strlen(end);
    while (peek()) {
      if (peek() == *end && j.source.size - pos >= n) {
        char t[4];
        if (!j.get(0, pos, t, n))
          return false;
        if (!memcmp(t, end, n)) {
          pos += n;
          return true;
        }
      }
      ++pos;
    }
    return j.fail();
  }
  bool parse() {
    if (take(char(0xef)) && !(take(char(0xbb)) && take(char(0xbf))))
      return j.fail();
    while (pos < j.source.size) {
      if (!take('<')) {
        if (!peek() || (!depth && !white(peek())))
          return j.fail();
        ++pos;
        continue;
      }
      if (!j.step())
        return false;
      if (take('?')) {
        if (!skip("?>"))
          return false;
      } else if (take('!')) {
        if (take('-') && take('-')) {
          if (!skip("-->"))
            return false;
        } else if (depth && take('[')) {
          for (char c : "CDATA[")
            if (c && !take(c))
              return j.fail();
          if (!skip("]]>"))
            return false;
        } else
          return j.fail(Error::unsupported);
      } else if (take('/')) {
        char k[48];
        if (!depth || !token(k) || strcmp(stack[--depth].name, k))
          return j.fail();
        space();
        if (!take('>'))
          return j.fail();
      } else if (!open())
        return false;
    }
    if (!root || depth || j.error != Error::ok)
      return j.fail();
    for (unsigned i = 0; i < j.s->zones; ++i) {
      auto &z = j.regions[i];
      if (z.length)
        continue;
      for (unsigned k = 0; k < j.s->zones; ++k) {
        auto &r = j.regions[k];
        if (r.trigger == z.trigger && r.lo <= z.hi && r.hi >= z.lo)
          z.length = std::max(z.length, r.position);
      }
    }
    return true;
  }
};
inline bool Job::decent() {
  static_assert(sizeof(DS) <= sizeof(loose.xml));
  return (new (loose.xml) DS{*this, 0, 0, false, {}, {}})->parse();
}
} // namespace r134::detail
