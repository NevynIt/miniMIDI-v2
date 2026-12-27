#include "engine.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace mm159;
using std::clamp;
static unsigned char raw[340];
static int16_t pcm[96000];
struct Voice {
  State osc[2]{};
  Insert low, second;
  float env[3]{}, phase[2]{}, mod[18]{};
  int note = -1, age = 0, vel = 0;
  bool down = false;
};
static Voice v[6];
static int p[340], stage, peak;
static unsigned seed;
static float unit(int x) { return clamp(x, 0, 127) / 127.f; }
static float wave(int type, float t, float width) {
  if (type == 1)
    return 1 - 4 * std::abs(t - .5f);
  if (type == 2)
    return 2 * t - 1;
  if (type == 3)
    return t < width ? 1 : -1;
  return float(std::sin(6.283185307179586 * t));
}
static void attack(int note, int velocity) {
  int n = p[32] == 2 ? 6 : 1;
  Voice *a = v;
  for (int i = 0; i < n; ++i) {
    if (v[i].note < 0) {
      a = v + i;
      break;
    }
    if (v[i].age > a->age)
      a = v + i;
  }
  if (!(p[32] == 1 && a->down)) {
    *a = Voice{};
    a->low.load(stock(Sound::Cascade)->insert[1]);
    a->second.load(stock(Sound::Kit)->insert[0]);
  }
  a->note = note;
  a->vel = velocity;
  a->down = true;
}
static void update(Voice &a) {
  float src[13] = {1, 0, 0, 0, unit(a.vel), unit(a.note)};
  for (int i = 0; i < 3; i++) {
    int b = 69 + 5 * i;
    float &e = a.env[i];
    int time = a.age - (i == 2 ? p[b] * 128 : 0);
    int attack = 64 + p[b + 1] * p[b + 1] * 2;
    int decay = 128 + int(127 * 127 *
                          unit(p[b + 2] + int((i == 2 ? 0 : a.mod[16 + i]))) *
                          unit(p[b + 2] + int((i == 2 ? 0 : a.mod[16 + i]))));
    if (!a.down)
      e = std::max(0.f, e - 32.f / (128 + p[b + 4] * p[b + 4] * 2));
    else if (time >= 0)
      e = time < attack ? (time + 32.f) / (attack + 32)
                        : 1 - (1 - unit(p[b + 3])) *
                                  std::min(1.f, float(time - attack) / decay);
    src[10 + i] = e;
  }
  for (int i = 0; i < 2; i++) {
    int b = 84 + 8 * i;
    float rate = unit(p[b + 5] + int(a.mod[14 + i]));
    float l = wave(p[b] % 4, a.phase[i], .5f);
    a.phase[i] += (.08f + 18 * rate * rate) / 1500;
    if (a.phase[i] >= 1)
      a.phase[i] -= 1;
    if (a.age >= p[b + 3] * 100) {
      src[6 + 2 * i] = (l + 1) / 2;
      src[7 + 2 * i] = l;
    }
  }
  std::fill_n(a.mod, 18, 0.f);
  if (stage >= 3)
    for (int j = 124; j < 204; j += 4)
      a.mod[p[j + 3]] += src[p[j]] * src[p[j + 1]] * (p[j + 2] - 64);
  for (int i = 0; i < 2; i++) {
    int b = 36 + i * 9;
    float pitch = a.note + (p[35] - 64) * 12 + p[b + 6] - 64 +
                  (p[b + 7] - 64) / 64.f + (a.mod[0] + a.mod[1 + i]) / 5;
    a.osc[i].r[1] =
        uint32_t(clamp(440.f * float(std::exp2(double(pitch - 69) / 12)), 1.f, 20000.f) *
                 89478.484375f);
  }
}
static void block(int16_t *out) {
  int sum[32]{}, active = 0;
  for (auto &a : v) {
    if (a.note < 0)
      continue;
    update(a);
    if (!a.down && !a.env[0]) {
      a.note = -1;
      continue;
    }
    ++active;
    int cut = clamp(int(p[64] + a.mod[12] + (p[68] - 64) * a.env[1] +
                        (a.note - 60) * unit(p[65])),
                    0, 127);
    int k = 2 + cut * cut * 125 / 16129;
    float gain = (stage ? a.env[0] : float(a.down)) *
                 (1 + (p[69] - 64) * (unit(a.vel) - 1) / 64);
    for (int j = 0; j < 32; j++) {
      float w[2];
      for (int i = 0; i < 2; i++) {
        auto &r = a.osc[i].r;
        int b = 36 + 9 * i, t = p[b];
        float x = r[0] / 4294967296.f;
        float width = .05f + .9f * unit(p[b + 2] + int(a.mod[5 + i]));
        if (t == 0 || t >= 14) {
          static constexpr Unit sine{
              VM, 3, {}, {{29, 64, 0, 1}, {26, 0, 64, 0}, {19, 0, 0, 0}}};
          w[i] = detail::synth(a.osc[i], sine, 0) / 32768.f;
          continue;
        } else if (t <= 2)
          w[i] = wave(t, x, width);
        else
          w[i] = wave(3, x, t == 13 ? .5f : t == 12 ? width : (12 - t) * .1f);
        r[0] += r[1];
      }
      seed = 1664525u * seed + 1013904223u;
      float x =
          w[0] * unit(p[54] + int(a.mod[7])) +
          w[1] * unit(p[55] + int(a.mod[8])) +
          w[0] * w[1] * unit(p[56] + int(a.mod[10])) +
          (int(seed >> 16) - 32768) / 32768.f * unit(p[57] + int(a.mod[9]));
      int dry = int(3000 * x);
      if (stage >= 2) {
        dry =
            clamp(int(dry * (1 + unit(p[61] + int(a.mod[11])))), -15000, 15000);
        int l = a.low.tick(dry, k), ll = a.second.tick(l, k);
        int filtered = p[63] < 2   ? (p[63] ? ll : l)
                       : p[63] < 4 ? l - ll
                                   : dry - l;
        dry = filtered + int((l - ll) * unit(p[66] + int(a.mod[13])));
      }
      sum[j] += int(dry * gain);
    }
    a.age += 32;
  }
  peak = std::max(peak, active);
  for (int j = 0; j < 32; j++)
    out[j] = clamp(sum[j], -32767, 32767);
}
extern "C" unsigned char *input() { return raw; }
extern "C" int voices() { return peak; }
extern "C" int footprint() {
  return sizeof(v) + sizeof(p) + sizeof(seed) + sizeof(peak) + sizeof(stage);
}
extern "C" int16_t *play(int level, int macro, int position) {
  if (level < 0 || level > 4 || macro < 0 || macro > 8 || position < 0 ||
      position > 127)
    return nullptr;
  for (int i = 0; i < 340; i++) {
    if (raw[i] > 127)
      return nullptr;
    p[i] = raw[i];
  }
  for (int j = 124; j < 204; j += 4)
    if (p[j] > 12 || p[j + 1] > 12 || p[j + 3] > 17)
      return nullptr;
  if (p[32] > 2 || p[36] > 29 || p[45] > 29 || p[63] > 5)
    return nullptr;
  if (level == 4)
    for (int m = 0; m < 8; m++) {
      int b = 204 + 17 * m, pos = macro == m + 1 ? position : p[b];
      for (int j = b + 1; j < b + 17; j += 4) {
        int id = p[j], target = id == 18   ? 64
                                : id == 20 ? 66
                                : id == 6  ? 38
                                : id == 7  ? 47
                                : id == 29 ? 72
                                : id == 28 ? 71
                                : id == 27 ? 70
                                           : 0;
        if (!target)
          continue;
        int x = p[j + 1], y = p[j + 2];
        float u = x == y ? float(pos >= x)
                         : clamp(float(pos - x) / (y - x), 0.f, 1.f);
        p[target] = clamp(p[target] + int(u * (p[j + 3] - 64) * 2), 0, 127);
      }
    }
  for (auto &a : v)
    a = Voice{};
  stage = level;
  seed = 1;
  peak = 0;
  for (int f = 0; f < 96000; f += 32) {
    if (f == 0)
      attack(48, 110);
    if (f == 12000)
      attack(55, 88);
    if (f == 24000)
      attack(63, 100);
    if (f == 36000 || f == 60000)
      for (auto &a : v)
        a.down = false;
    if (f == 48000)
      attack(60, 119);
    block(pcm + f);
  }
  return pcm;
}
