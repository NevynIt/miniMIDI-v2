#pragma once
namespace travel {
// Independent read-only audit, never needed for boot or playback.
// R142 274649dc384f crc.txt, prepared by Object Store R140.
unsigned audit() {
  struct File {
    const char *name;
    unsigned size, crc;
  };
  constexpr File bank[] = {{"M142A140/Loop.dspreset", 247, 0xbd387448},
                           {"M142A140/Small.dspreset", 318, 0xb7988096},
                           {"M142A140/U00.WAV", 131584, 0x668de064},
                           {"M142A140/U12.WAV", 66048, 0x089cdad9},
                           {"M142A140/U24.WAV", 33280, 0x9d9c5409}};
  unsigned count = 0;
  if (!disk::online || lib::scanning || iso.mode || library || playing)
    return count;
  for (auto &f : bank) {
    r134::Stamp stamp{};
    if (!r134::Fat::stat(&disk::files, f.name, stamp) || stamp.size != f.size)
      return count;
    unsigned sum = ~0u;
    for (unsigned i = 0; i < f.size; i += 2048) {
      auto n = std::min(2048u, f.size - i);
      if (!disk::online || library || playing ||
          !r134::Fat::read(&disk::files, f.name, i, disk::chunk, n))
        return count;
      sum = samples::update(sum, disk::chunk, n);
    }
    disk::files.close();
    if (~sum != f.crc)
      return count;
    ++count;
  }
  return count;
}
// One-shot test ticket. The only possible automatic playback is digital
// render to counters. Do not select any card alternate on reset.
constexpr unsigned cookie = 0x41504310;
unsigned mode = 4;
void bootMode() {
  auto word = watchdog_hw->scratch[0];
  watchdog_hw->scratch[0] = 0;
  if (watchdog_caused_reboot() && word >= cookie && word <= cookie + 3)
    mode = word - cookie;
}
} // namespace travel
