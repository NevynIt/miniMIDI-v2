#pragma once
#include "plan.hpp"
#include <stdio.h>

namespace r70 {
inline bool describe(const Patch &p, Result result, char *out, unsigned n) {
    auto s = p.stack;
    auto l = s.lane();
    auto start = s.startupMA(), run = s.runningMA(p.active()), clock = s.clockPF(), fs = s.fsPF();
    auto w = p.owner;
    int len = snprintf(out, n,
                       "{\"model\":70,\"result\":%u,\"phase\":%u,\"ticket\":%u,\"slot\":%u,"
                       "\"owners\":[%u,%u,%u,%u,%u,%u,%u,%u],\"pairs\":%u,\"feeds\":%u,"
                       "\"returns\":%u,\"inputs\":%u,\"baseBits\":%u,\"workerBits\":%u,"
                       "\"perLane\":%u,\"grants\":%u,\"acks\":%u,\"setupUs\":%u,\"bytes\":%u,"
                       "\"gates\":%u,\"gatesNoAudio\":%u,"
                       "\"fs\":[%u,%u],\"returns3\":%u,"
                       "\"start\":[%u,%u],\"run\":[%u,%u],\"clock\":[%u,%u],\"gap\":[%u,%u]}",
                       unsigned(result), unsigned(p.phase), p.serial, p.index, unsigned(w[0]), unsigned(w[1]),
                       unsigned(w[2]), unsigned(w[3]), unsigned(w[4]), unsigned(w[5]), unsigned(w[6]),
                       unsigned(w[7]), s.pairs(), s.feeds(), s.returns(), s.inputs(), l.base(), l.worker(),
                       l.count(), l.grants(), l.ackPackets(), s.ackUs(), s.bufferBytes(), s.gateReturns(),
                       s.gateReturns(true), fs.lo, fs.hi, s.returns(3), start.lo, start.hi, run.lo, run.hi,
                       clock.lo, clock.hi, quietFrames(1), quietFrames(4));
    return len >= 0 && unsigned(len) < n;
}
} // namespace r70
