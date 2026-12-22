#pragma once
// Copy this file and rehearsal.hpp into an isolated R101 digital test.
// Fresh player, no card, no peripheral I/O. Run one step per 48-frame block.
#include "r101/player.hpp"
#include "rehearsal.hpp"

namespace r108 {
using r106::Frame;
constexpr Frame frames = r106::stop + 24000;
static_assert(sizeof(r106::events) == 384 && r101::block == 48);

struct Reference {
  uint32_t bank;
  uint32_t crc[8];
  uint16_t peak[8];
};
// CRC32 of the entire bank, then each bar of R97 PCM16LE at ceiling 32767.
// Source of the golden values is R106 fixtures/bars.csv, not this checker.
inline constexpr Reference flash{
    0x3cc6d644,
    {0x47b75507, 0x9ac09087, 0xf8cfefee, 0x767458c5, 0xf24fe54b, 0x09e29147,
     0x83f0b75d, 0x031389fc},
    {7108, 9341, 7109, 10109, 3911, 5830, 10876, 14257}};
inline constexpr Reference synth{
    0,
    {0x2a800153, 0x3f81d14d, 0x8b36ab51, 0xeca7d0ad, 0x1a9b1172, 0xf67cd6a7,
     0x505d5ef9, 0xbf1ab7c7},
    {6033, 8400, 5710, 8095, 3854, 5035, 7913, 13510}};

struct Check {
  enum Result { more, complete, setup, packet, render, mismatch, tail };
  r106::Cursor cursor{};
  Frame frame{};
  uint32_t token{}, crc = ~0u;
  unsigned peak{};
  Result result = more;
  const Reference *ref{};

  template <class Bus>
  Result step(r96::Host<Bus> &host, r101::Player<r101::Digital> &player) {
    if (result != more)
      return result;
    auto &m = player.p.m;
    if (!frame) {
      auto src = m.attacks.source(8);
      if (src == r99::Source::sd || !host.observe || player.showing ||
          !(token = host.replay()) || !r106::prepare(player.p))
        return result = setup;
      ref = src == r99::Source::flash ? &flash : &synth;
      if (ref == &flash &&
          mmb1::crc32(mmb1::embedded, sizeof mmb1::embedded) != ref->bank)
        return result = setup;
    }
    if (host.session(r96::Origin::Replay) != token)
      return result = packet;
    if (m.panic || (frame && frame < r106::stop && !m.seq.transport().playing))
      return result = render;
    if (!cursor.dispatch(frame, [&](r106::Gesture g) {
          return host.receive(
              token,
              {uint8_t(16 * g.cable + (g.status >> 4)), g.status, g.a, g.b},
              frame / 48 * 1000);
        }))
      return result = packet;
    int16_t stereo[96], mono[48];
    player.drain(host);
    player.render(stereo);
    auto block = r97::fold48(stereo, mono, 32767);
    if (block.limited || m.panic || m.drops || m.seq.stats().overflow ||
        player.rejected || player.conflicts || host.stale || host.rejected)
      return result = render;
    if (frame >= r106::stop) {
      for (auto v : stereo)
        if (v)
          return result = tail;
      if (m.seq.transport().playing || m.attacks.active())
        return result = tail;
    } else {
      if (block.peak > peak)
        peak = block.peak;
      for (auto sample : mono) {
        crc ^= uint16_t(sample);
        for (int bit = 0; bit < 16; ++bit)
          crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
      }
      if ((frame + 48) % r106::bar == 0) {
        auto i = frame / r106::bar;
        if (~crc != ref->crc[i] || peak != ref->peak[i])
          return result = mismatch;
        crc = ~0u;
        peak = 0;
      }
    }
    frame += 48;
    if (frame == frames)
      result = cursor.done() ? complete : packet;
    return result;
  }

  // Also call on error. The fixture never arms an output or clears an existing
  // Panic.
  template <class Bus>
  void finish(r96::Host<Bus> &host, r101::Player<r101::Digital> &player) {
    player.sink.panic();
    host.detach(token);
    player.drain(host);
  }
};
} // namespace r108
