// Cross-compile the actual audio owner call sites, without a HAL or a main.
// These symbols let the ELF tools inspect the two type sizes without a probe.
#ifdef ORIGINAL_PLAYER
#include "../r101/player.hpp"
#else
#include "../checked/player.hpp"
#endif
using Player = r101::Player<r101::Digital>;
struct StubBus {};
using Listener = r96::Host<StubBus>;
extern "C" {
unsigned char sizeof_player[sizeof(Player)];
unsigned char sizeof_host[sizeof(Listener)];
unsigned char sizeof_owners[sizeof(Player::owner)];
void block48(Player &player, Listener &host, int16_t *out) {
    player.drain(host);
    player.render(out);
}
}
