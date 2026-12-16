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
API uint8_t *mailbox() {
  return transfer;
}
API float *input(int n) {
  return inputs[n];
}
API float *output(int n) {
  return outputs[n];
}
API const char *message() {
  return error.c_str();
}
API const char *fault() {
  return reason(vm->trace().fault);
}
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
API uint8_t *image() {
  return binary.data();
}
API unsigned before() {
  std::copy(prior.begin(), prior.end(), transfer);
  return prior.size();
}
API int restore(unsigned n) {
  return n <= MaxFile && vm->restore({transfer, n});
}
API const char *listing() {
  text = disassemble(vm->program());
  return text.c_str();
}
API int count() {
  return vm->program().code.size();
}
API int line(int pc) {
  return vm->program().lines[pc];
}
API const char *opcode(int pc) {
  text = instruction(vm->program(), pc);
  return text.c_str();
}
API double value(int i) {
  return vm->value(i);
}
API double raw(int i) {
  return uint32_t(vm->state().r[i]);
}
API int indirect(int i) {
  return vm->state().indirect[i];
}
API int control(int i, double v) {
  return vm->control(i, v);
}
API int midi(int cc, int v) {
  return vm->midi(cc, v);
}
API int pc() {
  return vm->trace().pc;
}
API int frame() {
  return vm->trace().frame;
}
API int steps() {
  return vm->trace().steps;
}
API int cost() {
  return vm->trace().cost;
}
API int depth() {
  return vm->trace().depth;
}
API int step() {
  return vm->step();
}
API int resume(int bp) {
  return vm->run(bp);
}
API int length(int id) {
  return vm->buffer(id).size;
}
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
