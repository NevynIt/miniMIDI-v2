// Offline link / footprint probe only. No peripherals or board-specific drivers.
#include "player.hpp"
namespace {
const uint8_t bytes[] = {
#include "project.inc"
};
mm164::Player player;
int16_t block[96];
volatile int result;
}
int main() {
  using namespace mm164;
  Ticket keys{}, surface{};
  if (!player.open(mm161::Source::bytes(bytes, sizeof bytes)) ||
      player.attach(Keys, keys) != Code::Ok || player.attach(APanel, surface) != Code::Ok ||
      player.activate(10) != Status::ok || !player.streams(3)) return 1;
  player.enabled=true;
  player.receive(surface,144,91,127);
  player.receive(surface,128,91,0);
  player.receive(keys,144,60,101);
  player.play(16,144,60,90);
  for(unsigned i=0;i<1000;i++){
    if(i==500)player.receive(keys,128,60,0);
    player.render(block,48);
    result=block[42];
  }
  player.panic();
  return 0;
}
