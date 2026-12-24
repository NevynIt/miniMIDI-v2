#include "player.hpp"
#include <cassert>
#include <fstream>
#include <vector>
int main(int argc, char **argv) {
  static mm164::Player p;
  std::ifstream in(argv[1], std::ios::binary);
  std::vector<uint8_t> b{std::istreambuf_iterator<char>(in), {}};
  if (!p.open(mm161::Source::bytes(b.data(), b.size()))) {
    printf("refused %s\n", p.error);
    return 1;
  }
  assert(!p.enabled && !p.song.transport().playing && p.song.rows() == 9 &&
         p.tape.take() == 2);
  p.enabled = true;
  std::ifstream ref("build/test/take.pcm", std::ios::binary);
  ref.seekg(304000 * 4);
  for (int i = 0; i < 2; ++i) {
    if (i)
      assert(p.tape.undo() == mm160::Status::ok);
    assert(p.tape.play() == mm160::Status::ok);
    for (int n = 0; n < 1000; n++) {
      short pcm[96], gold[96];
      assert(p.render(pcm, 48));
      assert(ref.read((char *)gold, 192));
      assert(!memcmp(pcm, gold, 192));
    }
    p.tape.stop();
  }
  printf(
      "Android return generation %u reopened, 96000 exact frames with undo\n",
      p.project.version());
}
