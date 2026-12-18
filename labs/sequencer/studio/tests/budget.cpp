// Compile only. Force external entry points to inspect Cortex M0+ code and stack sizes.
#include "project.hpp"
#include "train.hpp"
void start(studio::Train &t, mini::Sequencer &s) {
  t.start(s);
}
void tick(studio::Train &t, mini::Sequencer &s, unsigned ms) {
  t.tick(s, ms);
}
void lead(studio::Train &t, mini::Sequencer &s) {
  t.lead(s);
}
bool save(const mini::Sequencer &s, studio::score_io::Write w) {
  return studio::saveScore(s, w);
}
bool load(mini::Sequencer &s, studio::score_io::Read r) {
  return studio::loadScore(s, r);
}
