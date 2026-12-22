#pragma once
#include "halo.hpp"
#include "rack.hpp"
namespace quartet {
// Model ceilings for this rehearsal only. Replace with measured full-path
// costs before certifying a panel allocation.
constexpr r117::Fit fit{{{490000, 510000, 750, 950, 2, 2},
                         {160000, 250000, 750, 950, 1, 1},
                         {230000, 250000, 750, 950, 1, 1},
                         {64000, 250000, 750, 950, 0, 0}}};
constexpr unsigned prepare = 0xb1, vote = 0xb2;
inline halo::Packet proposal(const r117::Cue &cue) {
  halo::Packet p{};
  uint8_t bytes[r117::wire::cueBytes];
  r117::wire::encode(bytes, cue);
  auto raw = reinterpret_cast<uint8_t *>(&p);
  memcpy(raw, bytes + 2, 36);
  p.kind = prepare;
  halo::seal(p);
  return p;
}
inline halo::Packet delta(const halo::Packet &q, uint32_t boot) {
  if (q.kind != prepare)
    return halo::compose(q, boot);
  if (!boot || q.count || !halo::valid(q))
    return {};
  uint8_t bytes[r117::wire::cueBytes];
  auto raw = reinterpret_cast<const uint8_t *>(&q);
  memcpy(bytes + 2, raw, 36);
  r117::wire::seal(bytes, sizeof bytes, 1);
  r117::Cue cue{};
  if (!r117::wire::decode(bytes, sizeof bytes, cue))
    return {};
  auto result = r117::validate(cue.plan);
  if (cue.boot.id[3] != boot)
    result = r117::Code::reboot;
  if (result == r117::Code::ok)
    result = fit.board[3].check();
  // Stateless service, no remote activation. A owns the answer queue.
  auto v = r117::respond(cue, r117::D, boot, result);
  uint8_t record[r117::wire::voteBytes];
  r117::wire::encode(record, v);
  halo::Packet out{};
  memcpy(static_cast<void *>(&out), record, sizeof record);
  out.kind = vote;
  halo::seal(out);
  return out;
}
inline bool voted(const halo::Packet &p, r117::Vote &v) {
  return p.kind == vote && halo::valid(p) &&
         r117::wire::decode(reinterpret_cast<const uint8_t *>(&p),
                            r117::wire::voteBytes, v);
}
} // namespace quartet
