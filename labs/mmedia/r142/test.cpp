#include "host.hpp"
#include "play.hpp"
#include <fstream>
#include <string>
using namespace r142;
static Trial trial;
static uint32_t hash() {
  uint32_t sum = ~0u;
  int16_t block[96];
  for (unsigned i = 0; i < Frames; i += 48) {
    for (unsigned j = 0; j < 48; j++)
      for (unsigned k = 0; k < 2; k++)
        block[2 * j + k] = trial.pcm[k][i + j];
    sum =
        samples::update(sum, reinterpret_cast<uint8_t *>(block), sizeof block);
  }
  return ~sum;
}
int main() {
  trial.disk = host();
  unsigned ordinal, key, velocity, mode, count, stall, rolling, total = 0;
  std::string path;
  std::ifstream input("cases.txt");
  assert(input);
  while (input >> path >> ordinal >> key >> velocity >> mode >> count >>
         stall >> rolling >> trial.traceLength) {
    assert(trial.traceLength <= MaxTrace);
    for (unsigned i = 0; i < trial.traceLength; i++)
      input >> trial.timings[i];
    assert(trial.run(path.c_str(), ordinal, key, velocity, mode, count, stall,
                     rolling) == r134::Error::ok);
    uint32_t expected[sizeof(Metrics) / 4], crc;
    for (auto &x : expected)
      input >> x;
    input >> crc;
    auto actual = hash();
    if (!input || actual != crc ||
        memcmp(expected, &trial.result, sizeof(Metrics))) {
      fprintf(stderr, "case %u %s key=%u mode=%u expected=%08x actual=%08x\n",
              total, path.c_str(), key, mode, crc, actual);
      return 1;
    }
    ++total;
  }
  assert(total > 100);
  printf("Native and WASM matched all %u stereo PCM CRCs and 19 counters per "
         "case.\n",
         total);
}
