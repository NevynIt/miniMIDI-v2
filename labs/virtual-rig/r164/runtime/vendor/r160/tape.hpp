#pragma once
#include <cstdint>
#include <cstring>

namespace mm160 {
struct Stereo {
  int16_t l, r;
};
constexpr unsigned pageFrames = 480, pageBytes = 2048, rate = 48000;
enum class Status : uint8_t {
  ok,
  busy,
  empty,
  storage,
  length,
  conflict,
  feedback,
  phase,
  corrupt,
  read,
  write,
  sync,
  starved,
  full
};
inline const char *reason(Status s) {
  switch (s) {
  case Status::ok:
    return "ok";
  case Status::busy:
    return "stop or finish the current take";
  case Status::empty:
    return "no saved take";
  case Status::storage:
    return "missing storage callback";
  case Status::length:
    return "invalid length or insufficient page quota";
  case Status::conflict:
    return "use a fresh take ID";
  case Status::feedback:
    return "feedback must be 0..10000";
  case Status::phase:
    return "start the overdub at the wrap";
  case Status::corrupt:
    return "invalid tape or stale page";
  case Status::read:
    return "page unavailable";
  case Status::write:
    return "write failed";
  case Status::sync:
    return "commit failed";
  case Status::starved:
    return "read queue empty";
  case Status::full:
    return "write queue full";
  }
  return "unknown";
}

// Each take is an immutable logical object. Offset is page number * 2048.
// The host supplies a fresh ID and reserves the declared quota before capture.
struct Store {
  void *ctx;
  uint32_t maxPages;
  bool (*read)(void *, uint32_t id, uint32_t page, uint8_t *bytes);
  bool (*write)(void *, uint32_t id, uint32_t page, const uint8_t *bytes);
  bool (*sync)(void *, uint32_t id);
};
struct Manifest {
  uint8_t bytes[24];
};

namespace detail {
// R15 tape.hpp (696b6bee73f3), same page layout, CRC32 and record
// arithmetic. Explicit little endian and independent 32-bit take IDs.
inline uint32_t crc(const uint8_t *p, unsigned n) {
  uint32_t v = ~0u;
  while (n--) {
    v ^= *p++;
    for (int i = 0; i < 8; i++)
      v = (v >> 1) ^ ((0u - (v & 1u)) & 0xedb88320u);
  }
  return ~v;
}
inline void put(uint8_t *p, uint32_t x) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = uint8_t(x >> (8 * i));
}
inline uint32_t get(const uint8_t *p) {
  return p[0] | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline int16_t pcm(uint16_t code) {
  return int16_t(int(code ^ 0x8000) - 32768);
}
struct Page {
  uint8_t b[pageBytes];
  void store(unsigned i, Stereo x) {
    put(b + 12 + 4 * i, uint16_t(x.l) | (uint32_t(uint16_t(x.r)) << 16));
  }
  Stereo sample(unsigned i) const {
    auto x = get(b + 12 + 4 * i);
    return {pcm(uint16_t(x)), pcm(uint16_t(x >> 16))};
  }
  void seal(uint32_t id, uint32_t page, uint32_t length) {
    put(b, 0x3531544d);
    put(b + 4, page);
    put(b + 8, id);
    unsigned used = length - page * pageFrames;
    if (used > pageFrames) used = pageFrames;
    std::memset(b + 12 + 4 * used, 0, 2032 - 4 * used);
    put(b + 1932, length);
    put(b + 2044, crc(b, 2044));
  }
  bool valid(uint32_t id, uint32_t page, uint32_t length) const {
    return get(b) == 0x3531544d && get(b + 4) == page && get(b + 8) == id && get(b + 1932) == length &&
           get(b + 2044) == crc(b, 2044);
  }
};
template <unsigned N> struct Queue {
  Page pages[N];
  unsigned first = 0, count = 0;
  Page &front() { return pages[first]; }
  Page &tail() { return pages[(first + count) % N]; }
  void pop() {
    first = (first + 1) % N;
    --count;
  }
  void reset() { first = count = 0; }
};
} // namespace detail

// R141's parent/candidate model, reusable across projects. One owner.
// tick() never invokes the store. service() performs at most 'budget'
// complete transfers between renders. Neither function allocates memory.
template <unsigned Depth = 3> class Tape {
  static_assert(Depth >= 1 && Depth <= 1024);
  Store io;
  detail::Queue<Depth> reads, writes;
  Stereo opening[pageFrames];
  uint32_t current = 0, parent = 0, length = 0, candidate = 0, at = 0, nextRead = 0, nextWrite = 0;
  bool running = false, printing = false, cached = false;
  Status error = Status::ok;
  unsigned gain = 10000;
  uint32_t clips = 0;
  static uint32_t pages(uint32_t frames) { return frames ? 1 + (frames - 1) / pageFrames : 0; }
  Status fail(Status s) {
    stop();
    return error = s;
  }
  int16_t add(int dry, int old) {
    int x = dry + old * int(gain) / 10000;
    if (x > 32767) {
      ++clips;
      return 32767;
    }
    if (x < -32768) {
      ++clips;
      return -32768;
    }
    return int16_t(x);
  }
  Status fetch(uint32_t id, uint32_t page, uint32_t frames, detail::Page &p) {
    if (!io.read || !io.read(io.ctx, id, page, p.b)) return Status::read;
    return p.valid(id, page, frames) ? Status::ok : Status::corrupt;
  }
  Status admit(uint32_t id, uint32_t frames) const {
    if (!io.read || !io.write || !io.sync) return Status::storage;
    if (!id || id == current || id == parent) return Status::conflict;
    if (!frames || pages(frames) > io.maxPages) return Status::length;
    return Status::ok;
  }
  void arm(uint32_t id, unsigned feedback) {
    candidate = id;
    printing = true;
    gain = feedback;
    nextWrite = 0;
    clips = 0;
    writes.reset();
  }

public:
  explicit Tape(Store store) : io(store) {}
  Tape(const Tape &) = delete;
  Tape &operator=(const Tape &) = delete;
  uint32_t frames() const { return length; }
  uint32_t cursor() const { return at; }
  uint32_t take() const { return current; }
  uint32_t previous() const { return parent; }
  bool active() const { return running; }
  bool recording() const { return printing; }
  bool pending() const { return candidate != 0; }
  unsigned queued() const { return writes.count; }
  unsigned ready() const { return reads.count; }
  uint32_t clipped() const { return clips; }
  Status fault() const { return error; }

  void stop() {
    running = printing = cached = false;
    candidate = at = nextRead = nextWrite = 0;
    gain = 10000;
    reads.reset();
    writes.reset();
    if (!current) length = 0;
  }
  Status record(uint32_t id, uint32_t frames) {
    if (running) return Status::busy;
    if (current) return Status::conflict;
    auto rc = admit(id, frames);
    if (rc != Status::ok) return rc;
    error = Status::ok;
    running = true;
    length = frames;
    arm(id, 10000);
    return error;
  }
  Status overdub(uint32_t id, unsigned basisPoints = 10000) {
    if (!current) return Status::empty;
    if (!running || pending()) return Status::busy;
    if (basisPoints > 10000) return Status::feedback;
    if (at) return Status::phase;
    auto rc = admit(id, length);
    if (rc == Status::ok) arm(id, basisPoints);
    return rc;
  }
  Status play() {
    if (running) return Status::busy;
    if (!current) return Status::empty;
    error = Status::ok;
    running = true;
    return error;
  }
  Status undo() {
    if (running) return Status::busy;
    if (!parent) return Status::empty;
    for (uint32_t i = 0; i < pages(length); i++) {
      auto rc = fetch(parent, i, length, reads.tail());
      if (rc != Status::ok) return rc;
    }
    current = parent;
    parent = 0;
    return error = Status::ok;
  }

  Status service(unsigned budget = 1) {
    while (running && budget--) {
      // Prioritize an empty reader, then writes. The new reader can
      // start only after sync. Its first 10 ms are available immediately.
      bool drain = candidate && !printing;
      bool needRead = current && !drain && reads.count < Depth;
      if (needRead && (!reads.count || !writes.count)) {
        auto rc = fetch(current, nextRead, length, reads.tail());
        if (rc != Status::ok) return fail(rc);
        ++reads.count;
        nextRead = (nextRead + 1) % pages(length);
      } else if (writes.count) {
        auto &p = writes.front();
        p.seal(candidate, nextWrite, length);
        if (!io.write(io.ctx, candidate, nextWrite, p.b)) return fail(Status::write);
        writes.pop();
        ++nextWrite;
      } else if (drain) {
        if (!io.sync(io.ctx, candidate)) return fail(Status::sync);
        parent = current;
        current = candidate;
        candidate = 0;
      } else
        break;
    }
    return error;
  }

  Stereo tick(Stereo dry) {
    if (!running) return dry;
    const unsigned i = at % pageFrames;
    if (printing && writes.count == Depth) {
      fail(Status::full);
      return dry;
    }
    Stereo old{};
    if (cached)
      old = opening[i];
    else if (current || !printing) {
      if (!reads.count) {
        fail(Status::starved);
        return dry;
      }
      old = reads.front().sample(i);
    }
    Stereo out{add(dry.l, old.l), add(dry.r, old.r)};
    if (printing) {
      writes.tail().store(i, out);
      if (at < pageFrames) opening[i] = out;
    }
    ++at;
    if (i + 1 == pageFrames || at == length) {
      if (cached)
        cached = false;
      else if (current)
        reads.pop();
      if (printing) ++writes.count;
    }
    if (at == length) {
      at = 0;
      if (printing) {
        printing = false;
        gain = 10000;
        reads.reset();
        cached = true;
        nextRead = pages(length) > 1 ? 1 : 0;
      }
    }
    return out;
  }

  Status save(Manifest &m) const {
    if (pending()) return Status::busy;
    auto p = m.bytes;
    detail::put(p, 0x30363154);
    detail::put(p + 4, rate);
    detail::put(p + 8, length);
    detail::put(p + 12, current);
    detail::put(p + 16, parent);
    detail::put(p + 20, detail::crc(p, 20));
    return Status::ok;
  }
  // Setup only. Validate every referenced page before changing the take.
  Status restore(const Manifest &m) {
    if (running) return Status::busy;
    auto p = m.bytes;
    auto n = detail::get(p + 8), a = detail::get(p + 12), b = detail::get(p + 16);
    if (detail::get(p) != 0x30363154 || detail::get(p + 4) != rate ||
        detail::get(p + 20) != detail::crc(p, 20) || (!a && (b || n)) || (a && (!n || a == b)))
      return Status::corrupt;
    if (pages(n) > io.maxPages) return Status::length;
    uint32_t ids[] = {a, b};
    for (auto id : ids)
      if (id)
        for (uint32_t i = 0; i < pages(n); i++) {
          auto rc = fetch(id, i, n, reads.tail());
          if (rc != Status::ok) return rc;
        }
    current = a;
    parent = b;
    length = n;
    return error = Status::ok;
  }
};
} // namespace mm160
