#pragma once
#include "picker.hpp"
#include "station.hpp"
#include <array>
#include <bitset>

namespace atlas {
enum class Policy { Native, Dormant, Parked, Live, Churn };
enum class Param : uint8_t { Gain, Blend, Feedback };
enum class Fault : uint8_t { None, Install, Limit, Memory, Callback, Result };
constexpr unsigned hookCount = 512, pageBytes = 16 * 1024;
constexpr mm::View names[]{"gain", "blend", "feedback"};
constexpr mm::View sources[]{"voice.lua", "space.lua"};
constexpr unsigned voice = 0, space = 1;
struct Mapping {
  Param main, motion;
  uint8_t pads[8];
};
struct Page {
  Mapping map{};
  std::unique_ptr<mm::Job> job;
  bool enabled = false;
  Fault fault = Fault::None;
  unsigned calls = 0, failures = 0;
};
struct Feedback {
  int value[3]{};
  unsigned page = 0, revision = 0;
  int lamp = -1;
  bool choosing = false, sustained = false, stopped = false;
  unsigned keys = 0;
};
// One control owner. Destroy before Station. Call on the same core as other
// console jobs. Only copied primitive values cross the Lua boundary.
class Surface final : private mm::Instrument::Controls {
  void stopped(bool) override;
  mm::Station &station;
  apc::map::Picker picker;
  std::bitset<128> held, ringing, buttons;
  std::bitset<40> choosing;
  uint8_t count = 0;
  bool muted = false, pedal = false;
  int prior[3]{};
  int get(Param) const;
  void write(Param, int);
  void turn(int);
  void release(int);
  void fail(Page &, Fault);

public:
  Page pages[2];
  unsigned edits = 0, switches = 0, starts = 0, releases = 0, panics = 0;
  explicit Surface(mm::Station &);
  ~Surface() { station.synth.controls = nullptr; }
  bool install(unsigned page, Policy policy, mm::View source = {});
  bool configure(Policy);
  void midi(unsigned cable, int status, int data, int value, uint32_t ms);
  void panic();
  void resume();
  void refresh();
  Feedback feedback() const;
  unsigned current() const { return picker.page - 8; }
  unsigned calls() const { return pages[0].calls + pages[1].calls; }
};
} // namespace atlas
