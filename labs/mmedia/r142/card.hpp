#pragma once
#include "manifest.hpp"
#include "storage.hpp"
#include <sampler/crc.hpp>

// A separate operation on the R138 file service. Its normal save path remains
// untouched. The owner supplies an audited volume, free space and write grant.
// Never resume on error. Revoke writes and detach, even after cancellation.
namespace r142 {
struct Card {
  Prepare work;
  files::File input, output;
  char path[40];
  unsigned index, readBytes, sentBytes;
  bool pathFor(uint16_t id, unsigned file = fileCount) {
    memcpy(path, "M142", 4);
    for (unsigned i = 0; i < 4; i++)
      path[4 + i] = "0123456789ABCDEF"[(id >> (12 - 4 * i)) & 15];
    path[8] = 0;
    if (file == fileCount)
      return true;
    if (file >= fileCount || strlen(name(file)) + 10 > sizeof path)
      return false;
    path[8] = '/';
    strcpy(path + 9, name(file));
    return true;
  }
  bool match(files::Store &v, const char *p, unsigned n, unsigned want) {
    if (v.writing || !v.open(input, p))
      return false;
    bool ok = input.size() == n;
    uint32_t hash = ~0u;
    for (unsigned at = 0; ok && at < n;) {
      unsigned count = std::min(n - at, 2048u);
      ok = v.dev->poll() && v.at(input, at, work.input, count);
      if (ok)
        hash = samples::update(hash, work.input, count);
      at += count;
    }
    return v.close(input) && ok && ~hash == want;
  }
  bool source(files::Store &v) {
    return match(v, tide::patch, tide::small, presetCRC) &&
           match(v, tide::wave, tide::bytes, waveCRC);
  }
  // Accept a complete, verified match only. Incomplete folders stay unused.
  bool verify(files::Store &v, uint16_t id) {
    for (index = 0; index < fileCount; index++)
      if (!pathFor(id, index) || !match(v, path, length(index), checks[index]))
        return false;
    return true;
  }
#if !FF_FS_READONLY
  // Explicit Prepare command only. Reader and writer share one mount epoch.
  // R138's general open/create pair deliberately exclude this operation.
  bool prepare(files::Store &v, uint16_t id) {
    index = readBytes = sentBytes = 0;
    if (!v.valid(v.epoch) || !v.writing || v.handles || v.created ||
        !v.dev->writable() || !pathFor(id) || !v.dev->poll())
      return false;
    const auto epoch = v.epoch;
    auto service = [&]() {
      return v.valid(epoch) && v.dev->poll() && v.dev->writable();
    };
    if (!v.done(f_open(&input.h, tide::wave, FA_READ)))
      return false;
    input.epoch = epoch;
    input.saving = false;
    ++v.handles;
    if (input.size() != tide::bytes || !service() || !v.done(f_mkdir(path)))
      return false;
    v.created = true;
    for (; index < fileCount; index++) {
      if (!pathFor(id, index) || !service() ||
          !v.done(f_open(&output.h, path, FA_CREATE_NEW | FA_WRITE)))
        return false;
      output.epoch = epoch;
      output.saving = true;
      ++v.handles;
      unsigned total = 0;
      uint32_t hash = ~0u;
      auto read = [&](unsigned at, uint8_t *p, unsigned n) {
        if (!v.at(input, at, p, n))
          return false;
        readBytes += n;
        return true;
      };
      auto write = [&](const uint8_t *p, unsigned n) {
        unsigned sent = 0;
        if (n > length(index) - total || !v.write(output, p, n, sent) ||
            sent != n)
          return false;
        total += n;
        sentBytes += n;
        hash = samples::update(hash, p, n);
        return true;
      };
      if (!prepareFile(work, index, read, write, service) || !service() ||
          total != length(index) || ~hash != checks[index] || !v.sync(output) ||
          !v.close(output))
        return false;
    }
    return v.close(input) && service();
  }
#endif
};
} // namespace r142
