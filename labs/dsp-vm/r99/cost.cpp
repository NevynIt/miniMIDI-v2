// Cost markers only. Keep the two hot paths visible outside Live's inlining.
#include "player.hpp"
extern "C" void attacks(r99::Player *p,int (&dry)[8]) {
    p->mix<2>(dry);
}
extern "C" int reed(uint32_t pos,int velocity,int tone) {
    return r99::reed(pos,velocity,tone);
}
extern "C" uint8_t bytes[sizeof(r99::Player)];
uint8_t bytes[sizeof(r99::Player)];
