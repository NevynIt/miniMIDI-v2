#pragma once
#include "rehearsal.hpp"
#include <cstdio>
namespace routing {
constexpr const char *columns =
    "case,pad,slot,frame,press,pad_result,studio_result,reply,prior,prior_rev,requested,graph,revision,"
    "peer,peer_rev,gates,down,gen_1,attacks,releases,stale,duplicates,rejected,routed,main_peak,cue_peak,"
    "dry_peak,dry_first,drive_first,main_first,main_fnv,cue_fnv,dry_fnv";
struct Report {
  uint32_t main = 2166136261u, cue = 2166136261u, dry = 2166136261u;
  unsigned cueSlots = 0;
  void sample(const Rack &rack, const Tick &r) {
    for (unsigned n = 0; n < period; n++) {
      main = (main ^ uint16_t(rack.mainPCM()[n])) * 16777619u;
      cue = (cue ^ uint16_t(rack.cuePCM()[n])) * 16777619u;
      dry = (dry ^ uint16_t(rack.dryPCM()[n])) * 16777619u;
    }
    cueSlots += r.cuePeak != 0;
  }
  void row(char (&dst)[320], const Scenario &test, unsigned pad, const Tick &r) const {
    int n = snprintf(dst, sizeof(dst),
                     "%s,%s,%u,%u,%u,%s,%s,%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%"
                     "d,%d,%d,%08x,%08x,%08x",
                     test.name, pad ? "macro" : "snapshot", r.slot, r.slot * period, r.press, name(r.pad),
                     name(r.studio), r.reply, unsigned(r.before.graph), r.before.revision, r.requested,
                     unsigned(r.applied.graph), r.applied.revision, unsigned(r.peer.graph),
                     r.peer.revision, r.gates, r.down, r.generation, r.attacks, r.releases, r.stales,
                     r.duplicates, r.rejected, r.routed, r.mainPeak, r.cuePeak, r.dryPeak, r.dryFirst,
                     r.driveFirst, r.mainFirst, main, cue, dry);
    if (n < 0 || unsigned(n) >= sizeof(dst)) __builtin_trap();
  }
};
} // namespace routing
