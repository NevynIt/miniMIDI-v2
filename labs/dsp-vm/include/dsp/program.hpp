#pragma once
#include "midi.hpp"
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dsp {
constexpr int RegCount = 64, X = 64, Y = 65, Out = 66, Constants = 128, Channels = 8, Buffers = 8,
              Input = 8, Output = 16, Frames = 256;
constexpr unsigned MaxSamples = 65536, MaxCode = 4096, MaxFile = 1024 * 1024;
enum class Op : uint8_t {
#define INST(name, format) name,
#include "ops.inc"
#undef INST
  Count
};
struct Instruction {
  Op op;
  uint8_t a, b, c;
};
static_assert(sizeof(Instruction) == 4);
constexpr int target(Instruction i) { return i.b + i.c * 256; }
struct Spec {
  const char *name;
  const char *args;
};
inline constexpr Spec specs[] = {
#define INST(name, format) {#name, format},
#include "ops.inc"
#undef INST
};
struct Field {
  const char *name;
  bool index = false, written = false;
};
struct Layout {
  std::string_view name;
  std::span<const Field> fields;
};
const Layout *layout(std::string_view);
// Persistent kernel state lives exclusively in the caller's registers.
struct Native {
  uint8_t id;
  std::string_view name;
  Sample (*run)(Sample, Sample);
  unsigned cost;
  Sample (*group)(Sample, Word *) = nullptr;
  const Layout *bank = nullptr;
};
const Native *native(unsigned id);
struct Register {
  std::string name, kind, unit;
  double low = 0, high = 1, initial = 0;
  int cc = -1, curve = -1; // -1 linear, -2 log, otherwise table number
};
struct Buffer {
  std::string name;
  unsigned size = 0;
  enum Storage { Private, Shared, Stream } storage = Private;
  std::vector<Sample> table;
};
struct Label {
  std::string name;
  unsigned pc;
};
struct Program {
  int inputs = 0, outputs = 1;
  // Audio in, audio out, MIDI in, MIDI out. Names never reach the instruction loop.
  std::array<std::vector<std::string>, 4> ports;
  unsigned capacity = 64;
  unsigned midiInputs() const { return ports[2].size(); }
  unsigned midiOutputs() const { return ports[3].size(); }
  std::array<Register, RegCount> regs;
  std::array<Buffer, Buffers> buffers;
  std::vector<Label> labels;
  std::vector<Instruction> code;
  std::vector<Word> literals;
  std::vector<unsigned> lines;
  int entry(std::string_view name) const;
};
struct Result {
  Program program;
  std::string error;
  explicit operator bool() const { return error.empty(); }
};
Result assemble(std::string_view text);
std::string disassemble(const Program &);
std::string instruction(const Program &, unsigned pc);
std::vector<uint8_t> save(const Program &);
Result load(const uint8_t *, size_t);
int writes(Op op, int operand);
std::string validate(const Program &);
} // namespace dsp
