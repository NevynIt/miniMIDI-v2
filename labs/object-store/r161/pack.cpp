// mm161-pack NEW.mmp leaf1 file1 [leaf2 file2 ...]
#include "file.hpp"
using namespace mm161;
int main(int argc, char **argv) {
  if (argc < 4 || (argc & 1))
    return 2;
  File out;
  if (!out.open(argv[1], true))
    return 3;
  Builder save(out.sink());
  for (int i = 2; i < argc; i += 2) {
    File in;
    if (!in.open(argv[i + 1]))
      return 4;
    auto src = in.source();
    if (!save.add(argv[i], src, 0, src.size)) {
      std::fprintf(stderr, "%s: %s\n", argv[i], reason(save.status));
      return 5;
    }
  }
  if (!save.finish() || !out.close() || !out.open(argv[1]))
    return 6;
  Project check;
  if (check.open(out.source()) != Status::ok)
    return 7;
  std::printf("MMP1 %u entries %u bytes\n", check.count(), check.bytes());
}
