#include "media.hpp"
namespace media241 {
Status instrument(r134::Reader &r, r134::IO io, const char *path, U ordinal,
                  U gen, r134::Selection &s) {
  s.bytes = 0;
  s.sealed = false;
  if (!path || !io.stat || !io.read || !gen)
    return Status::malformed;
  if (!r134::suffix(path, ".sf2") && !r134::suffix(path, ".dspreset"))
    return Status::unsupported;
  using E = r134::Error;
  auto e = r.load(io, path, ordinal, gen, s);
  if (e == E::ok && (s.warnings & ~unsigned(r134::precision)))
    e = E::unsupported;
  if (e == E::ok)
    e = r.audit(io, s);
  if (e == E::ok)
    return Status::ready;
  s.bytes = 0;
  switch (e) {
  case E::unsupported:
    return Status::unsupported;
  case E::limit:
    return Status::limit;
  case E::missing:
  case E::ordinal:
    return Status::missing;
  case E::changed:
    return Status::changed;
  case E::io:
  case E::cancelled:
    return Status::io;
  default:
    return Status::malformed;
  }
}
static U le(const B *p) {
  return U(p[0]) | U(p[1]) << 8 | U(p[2]) << 16 | U(p[3]) << 24;
}
static void put(B *p, U v) {
  for (int i = 0; i < 4; i++)
    p[i] = B(v >> (8 * i));
}
Status wave(Bytes b, Asset &out) {
  out = {};
  const auto *p = b.p;
  if (!p || b.size < 12)
    return Status::malformed;
  if (memcmp(p, "RIFF", 4) || memcmp(p + 8, "WAVE", 4))
    return Status::unsupported;
  if (le(p + 4) != b.size - 8)
    return Status::malformed;
  U rate = 0, channels = 0, width = 0, len = 0, offset = 0;
  for (U i = 12; i < b.size;) {
    if (b.size - i < 8)
      return Status::malformed;
    U n = le(p + i + 4);
    auto tag = p + i;
    i += 8;
    if (n > b.size - i || (n & 1) > b.size - i - n)
      return Status::malformed;
    if (!memcmp(tag, "fmt ", 4)) {
      if (rate || n < 16)
        return Status::malformed;
      channels = le(p + i) >> 16;
      width = le(p + i + 12) >> 16;
      if (n != 16 || (le(p + i) & 65535) != 1 ||
          (channels != 1 && channels != 2) || (width != 16 && width != 24))
        return Status::unsupported;
      width /= 8;
      rate = le(p + i + 4);
      if (!rate || (le(p + i + 12) & 65535) != width * channels ||
          uint64_t(rate) * width * channels != le(p + i + 8))
        return Status::malformed;
      if (rate > 192000)
        return Status::unsupported;
    } else if (!memcmp(tag, "data", 4)) {
      if (!rate || offset || !n || n % (width * channels))
        return Status::malformed;
      offset = i;
      len = n;
    } else
      return Status::unsupported;
    i += n + (n & 1);
  }
  if (!len)
    return Status::malformed;
  out = {{p + offset, len, len / (width * channels), B(width), B(channels),
          LEFT230},
         rate,
         offset};
  return Status::ready;
}
Status writeWave(const Asset &a, B *dst, U cap, U &used) {
  used = 0;
  auto v = a.view;
  if (!v.data || !dst || !a.rate || a.rate > 192000 || !v.frames ||
      (v.channels != 1 && v.channels != 2) || (v.width != 2 && v.width != 3) ||
      uint64_t(v.frames) * v.channels * v.width != v.bytes)
    return Status::malformed;
  if (cap < 44 || v.bytes > cap - 44 || (v.bytes & 1) > cap - 44 - v.bytes)
    return Status::limit;
  used = 44 + v.bytes + (v.bytes & 1);
  memcpy(dst, "RIFF", 4);
  put(dst + 4, used - 8);
  memcpy(dst + 8, "WAVEfmt ", 8);
  put(dst + 16, 16);
  put(dst + 20, 1 + 65536u * v.channels);
  put(dst + 24, a.rate);
  put(dst + 28, a.rate * v.width * v.channels);
  put(dst + 32, v.width * v.channels + (U(v.width) << 19));
  memcpy(dst + 36, "data", 4);
  put(dst + 40, v.bytes);
  memcpy(dst + 44, v.data, v.bytes);
  if (v.bytes & 1)
    dst[used - 1] = 0;
  return Status::ready;
}
static U be(const B *p) {
  return U(p[0]) << 24 | U(p[1]) << 16 | U(p[2]) << 8 | p[3];
}
Status midi(Bytes b, U rate, Score &out) {
  out.count = out.rate = 0;
  auto p = b.p;
  if (!p || b.size < 14 || !rate || rate > 192000)
    return Status::malformed;
  if (memcmp(p, "MThd", 4) || be(p + 4) != 6 || p[8] || p[9] || p[12] & 128)
    return Status::unsupported;
  U ppqn = 256u * p[12] + p[13];
  if (!ppqn || p[10] || p[11] != 1 || b.size < 22 ||
      memcmp(p + 14, "MTrk", 4) || be(p + 18) != b.size - 22)
    return Status::malformed;
  U tick = 0, tempo = 500000, i = 22, count = 0;
  uint64_t time = 0;
  B running = 0;
  while (i < b.size) {
    U delta = 0;
    for (U k = 0;; k++) {
      if (i >= b.size || k == 4)
        return Status::malformed;
      B c = p[i++];
      delta = (delta << 7) | (c & 127);
      if (!(c & 128))
        break;
    }
    if (delta > MaxTick - tick)
      return Status::limit;
    tick += delta;
    time += uint64_t(delta) * tempo;
    // Split division keeps the exact floor without overflowing the product.
    uint64_t den = 1000000ull * ppqn;
    uint64_t frame = time / den * rate + (time % den) * rate / den;
    if (i >= b.size)
      return Status::malformed;
    B s = p[i] & 128 ? p[i++] : running;
    Event e{tick, frame, {}, 0};
    if (s == 255) {
      running = 0;
      if (b.size - i < 2)
        return Status::malformed;
      B type = p[i++], len = p[i++];
      if (type == 47) {
        if (len || i != b.size)
          return Status::malformed;
        out.count = count;
        out.ppqn = ppqn;
        out.endTick = tick;
        out.endFrame = frame;
        out.rate = rate;
        return Status::ready;
      }
      if (type != 81)
        return Status::unsupported;
      if (len != 3 || b.size - i < 3)
        return Status::malformed;
      tempo = (U(p[i]) << 16) | (U(p[i + 1]) << 8) | p[i + 2];
      i += 3;
      if (!tempo)
        return Status::malformed;
      e.tempo = tempo;
    } else {
      if (!s)
        return Status::malformed;
      if (s >= 240)
        return Status::unsupported;
      running = s;
      U n = (s & 224) == 192 ? 1 : 2;
      if (b.size - i < n || p[i] >= 128 || (n == 2 && p[i + 1] >= 128))
        return Status::malformed;
      e.midi = {s, p[i], B(n == 2 ? p[i + 1] : 0)};
      i += n;
    }
    if (count == EventCap)
      return Status::limit;
    out.entries[count++] = e;
  }
  return Status::malformed;
}
Status writeMidi(const Score &x, B *dst, U cap, U &used) {
  used = 0;
  if (!dst || !x.ppqn || x.ppqn > 32767 || x.endTick > MaxTick ||
      x.count > EventCap)
    return Status::malformed;
  B tmp[32 + 11 * EventCap] = "MThd\0\0\0\6\0\0\0\1\0\0MTrk";
  tmp[12] = x.ppqn >> 8;
  tmp[13] = x.ppqn;
  U n = 22, last = 0;
  auto vlq = [&](U d) {
    for (int j = 21; j >= 7; j -= 7)
      if (d >> j)
        tmp[n++] = 128 | ((d >> j) & 127);
    tmp[n++] = d & 127;
  };
  for (U i = 0; i < x.count; i++) {
    auto e = x.entries[i];
    auto m = e.midi;
    if (e.tick < last || e.tick > x.endTick)
      return Status::malformed;
    vlq(e.tick - last);
    last = e.tick;
    if (e.tempo) {
      if (e.tempo > 0xffffff || m.status)
        return Status::malformed;
      tmp[n++] = 255;
      tmp[n++] = 81;
      tmp[n++] = 3;
      tmp[n++] = e.tempo >> 16;
      tmp[n++] = e.tempo >> 8;
      tmp[n++] = e.tempo;
    } else {
      if (m.status < 128 || m.status >= 240 || m.a >= 128 || m.b >= 128)
        return Status::malformed;
      tmp[n++] = m.status;
      tmp[n++] = m.a;
      if ((m.status & 224) != 192)
        tmp[n++] = m.b;
    }
  }
  vlq(x.endTick - last);
  tmp[n++] = 255;
  tmp[n++] = 47;
  tmp[n++] = 0;
  if (n > cap)
    return Status::limit;
  tmp[20] = (n - 22) >> 8;
  tmp[21] = n - 22;
  memcpy(dst, tmp, n);
  used = n;
  return Status::ready;
}
} // namespace media241
