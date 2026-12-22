// Cost the same 48-frame Live entry with and without the insert. No device driver.
#include "music.hpp"
live::Music player;
extern "C" void audio48(int16_t *out) { player.render(out, 48); }
extern "C" void setting(int x, int y) {
#ifdef APC_REED_COLOUR
    player.colour.write(x, y);
#else
    (void)x;
    (void)y;
#endif
}
