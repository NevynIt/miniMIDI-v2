#pragma once
#include "instrument.hpp"
struct lua_State;
#if MM_R93
namespace routing {
class Rack;
}
#endif
namespace mm {
constexpr int nports = 3, nslots = 6;
#if defined(PICO_ON_DEVICE) || MM_R69
constexpr size_t txLimit = 1024, sourceLimit = 8192, jobLimit = 42 * 1024;
#else
constexpr size_t txLimit = 16384, sourceLimit = 32768, jobLimit = 128 * 1024;
#endif
enum class Mode { Closed, Shell, Run, Background, Boot };
struct Port {
  std::string input, output, history, cwd = "/", upload, pending, bytes;
  unsigned generation = 0, dropped = 0;
  bool binary = false, overflow = false, uploadHex = false;
  uint64_t touched = 0, timeout = 0;
  void write(View);
  void clearInput();
};
class Station;
struct Job {
  Station *station = nullptr;
  Mode mode = Mode::Closed;
  lua_State *state = nullptr, *co = nullptr;
  unsigned id = 0, port = 0, generation = 0;
  size_t used = 0, peak = 0, limit = jobLimit;
  uint64_t wake = 0;
  unsigned instructions = 0, turns = 0;
  std::string name, cwd, scratch;
  std::vector<Listing> listing;
  std::unique_ptr<Settings> staged;
  Settings &config();
  void print(View);
  bool open();
  // A private control job can install a smaller API with the same allocator.
  bool openWith(int (*initialize)(lua_State *));
  bool load(View code, bool multiline);
  void resume();
  ~Job();
};
struct Limits {
  unsigned slice = 512, maxInstructions = 2000000;
  size_t perState = jobLimit;
  int failAfter = -1; // inject persistent allocation failure, -1 disables
};
class Station {
  unsigned cursor = 0;
  bool submit(int port, View code, Mode mode, View source);

public:
  Sources &files;
  Instrument synth;
#if MM_R93
  routing::Rack *routes = nullptr;
#endif
  Limits limits;
  Port ports[nports];
  std::unique_ptr<Job> jobs[nslots];
  Mode mode(unsigned p) const {
    return jobs[p] ? jobs[p]->mode : Mode::Closed;
  }
  bool running(unsigned p) const {
    return jobs[p] && jobs[p]->co;
  }
  uint64_t now = 0;
#if MM_LEASE_STACK
  unsigned char *workspace = nullptr;
  bool usingWorkspace = false;
#endif
  unsigned openMask = 0;
  unsigned errors = 0, completed = 0;
  size_t lastPeak = 0;
  explicit Station(Sources &);
  ~Station();
  Station(const Station &) = delete;
  Station &operator=(const Station &) = delete;
  bool exec(int port, View code, Mode mode = Mode::Run, View source = "console");
  void line(int port, View text);
  void feed(int port, View bytes);
  void disconnect(int port);
  bool step(uint64_t ms);
  bool busy() const;
  void stop(unsigned slot);
  void panic();
  void resumeInput();
  std::string take(int port);
  std::string status() const;
  bool restore(View image);
  void boot(int port, View file = "boot.lua");
  std::string bootFile, saveFile;
};
std::string bindings();
const char *modeName(Mode);
} // namespace mm
