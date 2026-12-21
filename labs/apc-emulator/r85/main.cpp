#include "protocol.hpp"
namespace {
apc::bench::Trial trial;
char buf[640];
} // namespace
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
extern "C" EMSCRIPTEN_KEEPALIVE
#endif
    const char *
    exchange(const char *line) {
  return trial.step(line) && trial.report(buf, sizeof(buf)) ? buf : "ERR";
}
#ifndef __EMSCRIPTEN__
int main() {
  char line[52];
  while (fgets(line, sizeof(line), stdin)) {
    line[strcspn(line, "\r\n")] = 0;
    puts(exchange(line));
  }
}
#endif
