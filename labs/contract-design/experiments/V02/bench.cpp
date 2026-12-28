#include "voice.hpp"
using namespace voices;
using Selected = Job<Bank<WIDTH>>;
MINIMIDI_JOB_V1(selected, Selected, pb)
extern "C" {
Dispatch<SLOTS, WIDTH> bank;
Action commands[SLOTS];
Pcm pcm;
const unsigned ownerBytes __attribute__((used)) = sizeof(Owner<SLOTS>);
unsigned boot() { return bank.prepare(); }
unsigned run(unsigned block) {
  return bank.run(selected_pb, block, commands, pcm);
}
}
