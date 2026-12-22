#pragma once
#include "rig.hpp"
namespace crossing {
// MMP1 writes its directory last. Send offset + length before each chunk.
// The receiver only commits on the final nonzero size and zero count.
struct Export {
  bool (*send)(const void *, unsigned);
  bool packet(uint32_t pos, const uint8_t *data, unsigned n) {
    uint32_t header[] = {pos, n};
    return send(header, 8) && (!n || send(data, n));
  }
  bool save(Engine &p) {
    if (p.enabled || p.song.transport().playing || p.tape.active() ||
        p.graph.held() || p.rack.demand().voices)
      return false;
    auto size =
        p.save({this, 600000,
                [](void *ctx, uint32_t k, const Byte *s, unsigned n) {
                  return !n || static_cast<Export *>(ctx)->packet(k, s, n);
                },
                [](void *) { return true; }},
               p.project.version() + 1);
    return packet(size, nullptr, 0) && size;
  }
};
} // namespace crossing
