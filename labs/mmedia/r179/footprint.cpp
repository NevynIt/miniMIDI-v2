#include "banks.hpp"
#include "blocks.hpp"
mm179::Medium medium;
mm179::Blocks device;
unsigned char player[sizeof(mm164::Player)];
bool load(mm179::IO f) {
  if (!medium.mount(f))
    return false;
  return crossing::install(true, {&medium, 5969788, mm179::Medium::readGM}) &&
         crossing::install(false,
                           {&medium, 9984288, mm179::Medium::readPocket});
}
bool save(mm164::Player &p) {
  return medium.commit(p.save(medium.begin(), p.project.version() + 1));
}
mm160::Store pages() { return medium.store(); }
