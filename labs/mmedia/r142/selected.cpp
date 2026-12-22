// Explicit, local Prepare command. Portable code depends only on the supplied
// read, create, write, finish and service callbacks. This host sink exercises
// a fresh directory, checks exact writes and never replaces an existing file.
#include "host.hpp"
#include "instrument.hpp"
#include <charconv>
#include <string>
using namespace r142;
struct Folder {
  std::string base;
  FILE *f{};
  unsigned left = 0;
  bool create(const char *leaf, unsigned n) {
    if (f || !r134::validPath(leaf))
      return false;
    f = fopen((base + "/" + leaf).c_str(), "wbx");
    left = n;
    return f;
  }
  bool write(const uint8_t *p, unsigned n) {
    if (!f || !n || n > left || n > 2048 || fwrite(p, 1, n, f) != n)
      return false;
    left -= n;
    return true;
  }
  bool finish() {
    if (!f || left)
      return false;
    int result = fclose(f);
    f = nullptr;
    return result == 0;
  }
  ~Folder() {
    if (f)
      fclose(f);
  }
};
static Instrument instrument;
static Prepare work;
static r134::Reader reader;
static r134::Selection selected;
int main(int argc, char **argv) {
  if (argc != 10 ||
      (strcmp(argv[1], "Preview") && strcmp(argv[1], "Prepare"))) {
    fprintf(stderr, "usage selected Preview|Prepare path ordinal out spacing "
                    "highest down mono budgetBytes\n");
    return 2;
  }
  unsigned number[10]{};
  for (unsigned i : {3u, 5u, 6u, 7u, 8u, 9u}) {
    auto end = argv[i] + strlen(argv[i]);
    auto parsed = std::from_chars(argv[i], end, number[i]);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
      return 2;
  }
  if (number[8] > 1)
    return 2;
  auto io = host();
  auto e = reader.load(io, argv[2], number[3], 142, selected);
  if (e == r134::Error::ok)
    e = instrument.preview(selected,
                           {number[5], number[6], number[7], number[8] != 0});
  if (e != r134::Error::ok) {
    fprintf(stderr, "Preview %s\n", r134::reason(e));
    return 2;
  }
  printf("Keys %u–%u, %u B, %u WAVs, %u regions.\n", instrument.low,
         instrument.high, instrument.bytes, instrument.files, instrument.count);
  if (instrument.bytes > number[9])
    return 3;
  if (!strcmp(argv[1], "Preview"))
    return 0;
  Folder sink{argv[4]};
  unsigned next = 0;
  auto service = [&]() {
    if (instrument.done >= next) {
      printf("Preparing %u / %u B\n", instrument.done, instrument.bytes);
      next += 262144;
    }
    return true;
  };
  if (mkdir(argv[4], 0700) || mkdir((sink.base + "/Waves").c_str(), 0700))
    return 3;
  if (!instrument.prepare(selected, io, work, number[9], sink, service))
    return 4;
  r134::Selection result;
  auto preset = sink.base + "/Prepared.dspreset";
  if (reader.load(io, preset.c_str(), 0, 1, result) != r134::Error::ok ||
      result.zones != instrument.count || result.warnings)
    return 5;
  printf("Ready %s (%u B)\n", preset.c_str(), instrument.done);
}
