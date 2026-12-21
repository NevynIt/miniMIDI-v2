// Fixed-width observation protocol for the native binary, WASM and local page.
// These buffers belong to the lab, not to the inter-board protocol.
#include "slot.hpp"
#ifdef NATIVE
#include <cstdio>
#endif
using namespace unison;

static Request request;
static Response response;
static Engine engine;
static Bridge link(engine);

#ifdef __wasm__
#define API(name) __attribute__((export_name(#name)))
#else
#define API(name)
#endif
extern "C" {
API(inputs) Request *inputs() { return &request; }
API(step) Response *step() {
  return runSlot(engine, link, request, response);
}
}
#ifdef NATIVE
int main() {
  while (std::fread(&request, sizeof(request), 1, stdin)) {
    if (!step() || std::fwrite(&response, sizeof(response), 1, stdout) != 1)
      return 1;
  }
  return std::ferror(stdin) ? 2 : 0;
}
#endif
