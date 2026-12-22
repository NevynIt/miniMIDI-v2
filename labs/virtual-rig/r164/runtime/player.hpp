#pragma once
#include "vendor/r156/portable/p85.hpp"
#include "vendor/r157/r157/apc.hpp"
#include "vendor/r158/project.hpp"
#include "vendor/r159/rack.hpp"
#include "vendor/r160/follow.hpp"
#include "vendor/r161/boot.hpp"
#include "vendor/r161/mm161.hpp"

namespace mm164 {
using Byte = uint8_t;
using Frame = uint64_t;
using Sound = mm159::Sound;
using Status = mm159::Status;
using Code = r158::Code;
using Ticket = r158::Ticket;
using Event = r158::Event;
using r158::bit;
constexpr unsigned Rate = 48000, Voices = 6, Pages = 3;
enum Role : uint32_t {
  Keys = 101,
  AKeys,
  APanel,
  Piano,
  BKeys,
  BPanel,
  RackOut = 110,
  Samples,
  Return,
  Main,
  Storage
};
constexpr Byte columns[] = {10, 2, 1, 3, 4, 5, 6, 7};
constexpr const char *assets[] = {"Wood.wav", "Dusk.wav"};
struct Host {
  void *context{};
  void (*event)(void *, Byte, const Event &){}; // applied cable, no sender
  void (*external)(void *, const p85::Event &){};
  mm160::Store pages{}; // immutable IDs, reserve new ones for each print
};
struct Slot {
  mm159::Patch patch;
  Byte volume = 110, minimum = 0, limit = Voices;
};
struct Settings {
  Byte magic[4] = {'M', '1', '6', '4'};
  Byte version = 1, streams = 0, send = 24, reserved = 0;
  Slot slot[16];
};
static_assert(sizeof(Settings) == 5608);
struct Player {
  Host host;
  Settings settings{};
  mm159::Rack<Voices, Pages> rack;
  r158::Graph graph;
  mini::Sequencer song;
  apc::Project<1> set;
  apc::Surface a, b;
  p85::Surface piano;
  mm161::Project project;
  mm161::Stream sample[2];
  mm160::Tape<1> tape;
  bool enabled = false;
  unsigned rejected = 0;
  const char *error = nullptr;
  Status last = Status::ok;
  unsigned systems = 0;
  explicit Player(Host = {});
  Player(const Player &) = delete;
  Player &operator=(const Player &) = delete;
  Frame frame() const { return rack.frame(); }
  bool heads() { return mm160::publishHeads(song, set); }
  bool feedback(unsigned view, apc::Feedback &);
  Code attach(r158::Key, Ticket &, r158::Path = r158::Path::Virtual);
  Code detach(Ticket);
  Code receive(Ticket, Byte status, Byte a, Byte b);
  unsigned selection(unsigned view) const { return views[view & 1].selected; }
  bool panel(unsigned view, unsigned cable, Byte status, Byte n, Byte v);
  bool play(Byte slot, Byte status, Byte a, Byte b);
  bool render(int16_t *stereo, unsigned frames); // advances the shared clock, even muted
  void panic();
  bool resume();
  Status activate(unsigned slot, const mm159::Patch *replacement = nullptr, bool single = false);
  Status program(unsigned slot, Sound sound, bool single = false);
  Status disable(unsigned slot);
  Status configure(unsigned slot, unsigned minimum, unsigned limit);
  bool streams(Byte mask);
  // Only install into a fresh candidate. Keep both inputs immutable and at stable addresses.
  bool open(mm161::Source source);
  uint32_t save(mm161::Sink inactive, uint32_t generation);
  bool good() const { return !error; }
  void clearError() {
    error = nullptr;
    last = Status::ok;
  }

private:
  struct Browser {
    Player *player;
    unsigned selected = 1;
    bool accepted = true;
  } views[2]{{this}, {this}};
  static void browse(void *, r135::Key, int);
  mm159::Insert fx[2];
  r158::Graph::Audio work;
  int16_t block[96], wet[96], voices[96];
  int16_t *out = nullptr;
  Frame base = 0;
  Frame gate[16]{};
  Byte preview[16]{};
  // First accepted stream attack owns its FIFO position even after natural end.
  uint16_t waiting[2][128]{}, owner[2][128]{};
  uint32_t stored[2]{};
  bool inScore = false, resetting = false, clockPending = false;
  Event clock{};
  r158::Project candidate;
  bool fail(const char *);
  Status report(Status);
  bool renderTo(Frame);
  void service();
  void reset();
  void controller(const apc::Event &);
  void wrap(const p85::Event &);
  bool music(Byte, const Event &);
  const char *edit(const apc::State &, const apc::State &);
  void syncPatch(unsigned);
  void mix();
  bool graphRead();
  bool readSurfaces();
  bool readPage(uint32_t, uint32_t, Byte *);
  static bool readPage(void *, uint32_t, uint32_t, Byte *);
  static bool writePage(void *, uint32_t, uint32_t, const Byte *);
  static bool syncPage(void *, uint32_t);
  static bool storage(void *, bool, uint32_t, Byte *, unsigned);
};
} // namespace mm164
