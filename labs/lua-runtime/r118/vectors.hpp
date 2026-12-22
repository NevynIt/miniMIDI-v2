#pragma once
#include "console.hpp"
namespace demo {
using namespace r118;
struct Upload {
  u8 bytes[64]{};
  Command first{}, parts[4]{}, commit{};
  explicit Upload(u32 id = 1, u32 rev = 1, u32 when = 16, u32 token = 701, unsigned density = 4) {
    for (unsigned i = 0; i < 32; i++)
      if (i % (32 / density) == 0) {
        bytes[2 * i] = i == 0 ? 62 : i == 8 ? 65 : 69;
        bytes[2 * i + 1] = 96;
      }
    first.op = 'P';
    first.n = 20;
    put(first.data, token);
    put(first.data + 4, id);
    put(first.data + 8, rev);
    put(first.data + 12, when);
    first.data[16] = 2;
    pair(first.data + 18, crc(bytes, 64));
    for (unsigned i = 0; i < 4; i++) {
      auto &d = parts[i];
      d.op = 'D';
      d.n = 25;
      put(d.data, token);
      put(d.data + 4, id);
      d.data[8] = i;
      std::memcpy(d.data + 9, bytes + 16 * i, 16);
    }
    commit.op = 'C';
    commit.n = 8;
    put(commit.data, token);
    put(commit.data + 4, id);
  }
  Code stage(Console &c) const {
    Reply reply;
    Code status = c.handle(first, reply);
    for (const auto &part : parts)
      if (status == Code::waiting) status = c.handle(part, reply);
    return status == Code::waiting ? c.handle(commit, reply) : status;
  }
};
} // namespace demo
