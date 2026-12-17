#include "dsp/vm.hpp"
#include <emscripten/emscripten.h>
#include <memory>

using namespace dsp;
namespace {
std::unique_ptr<VM> vm;
std::vector<uint8_t> binary, prior;
std::string error, text;
uint8_t transfer[MaxFile];
float inputs[Channels][Frames], outputs[Channels][Frames], view[MaxSamples];
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API uint8_t *mailbox() { return transfer; }
API float *input(int n) { return inputs[n]; }
API float *output(int n) { return outputs[n]; }
API const char *message() { return error.c_str(); }
API const char *fault() { return reason(vm->trace().fault); }
API int build(unsigned size, int isBinary, int keep, unsigned rate) {
  if (size > MaxFile) {
    error = "File too large";
    return 0;
  }
  auto result = isBinary ? load(transfer, size) : assemble({(char *)transfer, size});
  error = result.error;
  if (!result)
    return 0;
  auto next = std::make_unique<VM>(std::move(result.program), rate);
  if (keep && vm)
    next->preserve(*vm);
  vm = std::move(next);
  binary = save(vm->program());
  vm->snapshot(prior);
  return binary.size();
}
API uint8_t *image() { return binary.data(); }
API unsigned before() {
  std::copy(prior.begin(), prior.end(), transfer);
  return prior.size();
}
API int restore(unsigned n) { return n <= MaxFile && vm->restore({transfer, n}); }
API const char *listing() {
  text = disassemble(vm->program());
  return text.c_str();
}
API int count() { return vm->program().code.size(); }
API int line(int pc) { return vm->program().lines[pc]; }
API const char *opcode(int pc) {
  text = instruction(vm->program(), pc);
  return text.c_str();
}
API double value(int i) { return vm->value(i); }
API double raw(int i) { return uint32_t(vm->state().r[i]); }
API int indirect(int i) { return vm->state().indirect[i]; }
API int control(int i, double v) { return vm->control(i, v); }
API double mapped(int reg, int pos) { return vm->mapped(reg, pos); }
API double factor(int reg) { return vm->factor(reg); }
API int midi(int cc, int v) { return vm->midi(cc, v); }
API int pc() { return vm->trace().pc; }
API int frame() { return vm->trace().frame; }
API int steps() { return vm->trace().steps; }
API int cost() { return vm->trace().cost; }
API int depth() { return vm->trace().depth; }
API int step() { return vm->step(); }
API int resume(int bp) { return vm->run(bp); }
API int length(int id) { return vm->buffer(id).size; }
API float *buffer(int id) {
  auto v = vm->buffer(id);
  for (unsigned j = 0; j < v.size; j++)
    view[j] = float(decode(v.data[j]));
  return view;
}
API void start(int n, int event) {
  vm->snapshot(prior);
  vm->begin(n, Hook(event));
  if (vm->trace().fault != Fault::None)
    return;
  for (int i = 0; i < vm->program().inputs; i++) {
    auto dst = vm->buffer(Input + i);
    for (int j = 0; j < n; j++) {
      float x = inputs[i][j];
      dst.data[j] = encode(std::isfinite(x) ? std::clamp(x, -1.f, 1.f) : 0.f);
    }
  }
}
API int render(int n, int event, int bp) {
  start(n, event);
  if (n < 1 || n > Frames)
    return -1;
  vm->run(bp);
  bool hit = vm->running();
  if (hit)
    vm->run();
  for (int i = 0; i < vm->program().outputs; i++) {
    auto src = vm->buffer(Output + i);
    for (int j = 0; j < n; j++)
      outputs[i][j] = float(decode(clip(src.data[j])));
  }
  return vm->trace().fault != Fault::None ? -1 : int(hit);
}

#include "dsp/debug.hpp"
namespace {
std::unique_ptr<Rack> machine;
std::unique_ptr<Debugger> debugger;
std::vector<uint8_t> checkpoint;
std::array<Event, Rack::MaxEvents> pending;
int queued = 0;
VM &unit(int i) { return *machine->parts.at(i).vm; }
} // namespace
API void rackInit(int rate) {
  debugger.reset();
  machine = std::make_unique<Rack>(rate);
  debugger = std::make_unique<Debugger>(*machine);
  queued = 0;
}
API int rackAdd(unsigned n, int compiled) {
  if (n > MaxFile)
    return 0;
  bool ok =
      compiled ? machine->loadPackage({transfer, n}) : machine->add({(const char *)transfer, n});
  error = machine->error;
  return ok ? machine->parts.size() : 0;
}
API unsigned rackImage() {
  binary = machine->package();
  return binary.size();
}
API const char *rackSource() {
  text = machine->manifest();
  return text.c_str();
}
API unsigned partImage(int part) {
  binary = save(unit(part).program());
  return binary.size();
}
API const char *partName(int part) { return machine->parts.at(part).name.c_str(); }
API const char *instrumentName(int g) { return machine->instruments.at(g).name.c_str(); }
API double partInfo(int part, int kind) {
  auto &p = machine->parts.at(part);
  switch (kind) {
  case 0:
    return p.group;
  case 1:
    return p.voice;
  case 2:
    return p.definition;
  case 3:
    return p.mix;
  case 4:
    return p.disabled    ? -1
           : p.asleep    ? 0
           : p.group < 0 ? 1
                         : machine->instruments[p.group].voices[p.voice].mode;
  case 5:
    return p.group < 0 ? -1 : machine->instruments[p.group].voices[p.voice].key;
  case 6:
    return p.vm->trace().pc;
  case 7:
    return p.vm->trace().depth;
  case 8:
    return p.vm->trace().cost;
  case 9:
    return p.vm->trace().steps;
  case 10:
    return p.group < 0 ? -1 : machine->instruments[p.group].bus;
  case 11:
    return p.group < 0 ? -1 : machine->instruments[p.group].base + p.voice * 3;
  case 12:
    return p.group < 0 ? -1 : machine->instruments[p.group].channel;
  case 13:
    return p.group < 0 ? -1 : machine->instruments[p.group].source;
  }
  return 0;
}
API int rackEvent(int frame, int type, int source, int channel, int a, int b, double value) {
  if (queued == Rack::MaxEvents)
    return 0;
  pending[queued++] = {frame, type, source, channel, a, b, value};
  return 1;
}
API int rackBegin(int n) {
  const float *ptr[Channels];
  for (int i = 0; i < Channels; i++)
    ptr[i] = inputs[i];
  bool ok = debugger->begin(n, ptr, {pending.data(), size_t(queued)});
  queued = 0;
  return ok;
}
API int rackDrive(int steps, int frames, int armed, int skip, int live) {
  return debugger->drive(steps, frames, armed, skip, live);
}
API void rackAudio() {
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < machine->frames; j++)
      outputs[i][j] = machine->output(i, j);
}
API int rackPosition(int k) {
  switch (k) {
  case 0:
    return machine->current;
  case 1:
    return machine->frame;
  case 2:
    return machine->steps;
  case 3:
    return machine->eventIndex;
  case 4:
    return debugger->last;
  case 5:
    return debugger->writer;
  case 6:
    return debugger->pc;
  case 7:
    return debugger->event;
  }
  return -1;
}
API const char *partError(int i) { return reason(unit(i).trace().fault); }
API void clearBreaks() { debugger->stops.clear(); }
API void breakpoint(int part, int buf, int i, int pc, int op, double test) {
  if (debugger->stops.size() < 64)
    debugger->stops.push_back({{part, buf, i}, pc, op, test});
}
API void follow(int part, int buf, int at) {
  debugger->follow = {part, buf, at};
  debugger->clear();
}
API double readCell(int part, int buf, int at) { return Cell{part, buf, at}.read(*machine); }
API int rackEdit(int part, int buf, int at, double v, int raw) {
  return machine->edit(part, buf, at, v, raw);
}
API double partRaw(int i, int r, int high) {
  auto word = uint64_t(unit(i).state().r.at(r));
  return uint32_t(word >> (high ? 32 : 0));
}
API int partIndirect(int i, int idx) { return unit(i).state().indirect.at(idx); }
API int globalLength(int b) { return machine->shared.at(b).size(); }
API int isStream(int b) { return machine->streaming.at(b); }
API int partLength(int part, int buf) {
  auto &v = unit(part);
  if (buf == 24 || buf == 25)
    return 4 * (buf == 24 ? v.incoming : v.outgoing).count;
  return v.buffer(buf).size;
}
API double partFactor(int part, int r) { return unit(part).factor(r); }
API int rackSnapshot() {
  machine->snapshot(checkpoint);
  if (checkpoint.size() > MaxFile)
    return 0;
  std::copy(checkpoint.begin(), checkpoint.end(), transfer);
  return checkpoint.size();
}
API int rackRestore(unsigned n) { return n <= MaxFile && machine->restore({transfer, n}); }
API int affected(int i, int col) {
  Rack::Write w[9];
  int n = machine->destinations(w);
  if (i < 0 || i >= n)
    return -2;
  switch (col) {
  case 0:
    return w[i].part;
  case 1:
    return w[i].buffer;
  case 2:
    return w[i].first;
  default:
    return w[i].count;
  }
}

// Host-only views of bounded MIDI buffers. The audio path reads the same bytes
// that the VM and the handoff see. Steps are local to the recorded block.
API int lessonMidi(int query) {
  if (!query)
    return vm->incoming.append({144, 60, 96, 3, 1});
  if (query == 1)
    return vm->outgoing.count;
  if (query == 2)
    return vm->outgoing.word(0);
  return vm->actions;
}
API int midiInfo(int part, int out, int row, int field) {
  auto &v = unit(part);
  auto &list = out ? v.outgoing : v.incoming;
  if (row < 0) {
    if (field == 0)
      return list.count;
    if (field == 1)
      return list.dropped;
    if (field == 2)
      return list.capacity();
    if (field == 3)
      return v.actions;
    if (field == 4)
      return machine->parts[part].connected;
    return 0;
  }
  if (unsigned(row) >= list.count)
    return -1;
  auto &o = list.origins[row];
  switch (field) {
  case 0:
  case 1:
  case 2:
  case 3:
    return list.word(4 * row + field);
  case 4:
    return o.step;
  case 5:
    return o.frame;
  case 6:
    return o.pc;
  case 7:
    return o.input;
  case 8:
    return o.edit;
  case 9:
    return o.original.status | int(o.original.data1) << 8 | int(o.original.data2) << 16;
  case 10:
    return list.get(row).valid(out ? v.program().midiOutputs() : v.program().midiInputs());
  default:
    return -1;
  }
}
