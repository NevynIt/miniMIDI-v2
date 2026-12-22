#pragma once
#include "quartet.hpp"
namespace quartet {
inline bool number(const char *&p, U &value) {
  if (*p < '0' || *p > '9')
    return false;
  value = 0;
  do {
    unsigned digit = *p++ - '0';
    if (value > (UINT32_MAX - digit) / 10)
      return false;
    value = value * 10 + digit;
  } while (*p >= '0' && *p <= '9');
  return true;
}
inline bool arg(const char *&p, U &value) {
  return *p == ' ' && number(++p, value);
}
#if !defined(R120_ROLE) || R120_ROLE == 0
inline const char *command(Leader &a, const char *s, char *out, unsigned cap) {
  U id, base, parts, room, n;
  if (!strcmp(s, "state")) {
    auto &r = a.rack.read();
    snprintf(out, cap,
             "Q %u %u %u %u %u %s %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u "
             "%u %u %u %u %u %u %u %u %u",
             unsigned(a.now), unsigned(r.revision), unsigned(r.request),
             unsigned(r.target), unsigned(r.appliedId), rt::name(r.result),
             r.need, r.got, r.live.parts, r.live.room, unsigned(a.mask),
             unsigned(a.solo), unsigned(a.bypass), unsigned(a.held),
             unsigned(a.answers), unsigned(a.good[0]), unsigned(a.good[1]),
             unsigned(a.bad), unsigned(a.clips), unsigned(a.boots.id[3]),
             unsigned(a.peak[0]), unsigned(a.peak[1]), unsigned(a.peak[2]),
             unsigned(a.peak[3]), unsigned(a.peak[4]), unsigned(a.boots.id[0]),
             unsigned(a.boots.id[1]), unsigned(a.boots.id[2]), unsigned(a.hash),
             unsigned(a.plan.run));
    return out;
  }
  if (!strcmp(s, "panic")) {
    a.panic();
    return "panic";
  }
  if (a.gate.muted())
    return "stopped";
  if (!strncmp(s, "edit ", 5)) {
    s += 4;
    if (arg(s, id) && arg(s, base) && arg(s, parts) && arg(s, room) && !*s)
      return rt::name(a.edit(id, base, parts, room));
  }
  if (!strcmp(s, "dry")) {
    a.bypass = true;
    a.solo = 0;
    return "dry";
  }
  if (!strcmp(s, "mix")) {
    a.bypass = false;
    a.solo = 0;
    return "mix";
  }
  if (!strncmp(s, "solo ", 5)) {
    s += 4;
    if (arg(s, n) && !*s && n <= 4) {
      a.solo = n;
      a.bypass = false;
      return "solo";
    }
  }
  if (!strncmp(s, "cut ", 4)) {
    s += 3;
    if (arg(s, n) && !*s && (n == 0 || n == 2 || n == 4 || n == 8)) {
      a.mask = n;
      if (n & 8) {
        a.song = a.future = {};
        a.client.cancel();
      }
      return "cut";
    }
  }
  return "invalid";
}
#endif
} // namespace quartet
