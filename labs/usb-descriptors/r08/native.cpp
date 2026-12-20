// Memory-only adapter to the same entry points as the WASM worker.
#include "live.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
uint8_t* storage();
bool start();
void detach();
const char* command(const char*, bool);
const engine::Frame* render();
}
static FILE* trace;
extern "C" void studio_trace(uint64_t frame, int kind, int target, int a, int b, int status) {
    if (trace)
        fprintf(trace, "%llu,%d,%d,%d,%d,%d\n", (unsigned long long)frame, kind, target, a, b, status);
}
int main() {
    storage();
    if (!start())
        return 1;
    char line[1024];
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "run ", 4)) {
            int blocks = atoi(line + 4);
            uint32_t hash = 2166136261u;
            int samples[2]{};
            while (blocks--) {
                auto* out = render();
                for (unsigned i = 0; i < engine::frames; i++) {
                    int16_t pair[2];
                    static_assert(sizeof *out == sizeof pair);
                    memcpy(pair, out + i, sizeof pair);
                    for (int c = 0; c < 2; c++) {
                        samples[c] += pair[c] != 0;
                        hash = (hash ^ uint16_t(pair[c])) * 16777619u;
                    }
                }
            }
            printf("[%u,%d,%d]\n", hash, samples[0], samples[1]);
        } else if (!strcmp(line, "trace")) {
            trace = fopen("build/r08/trace.csv", "w");
            if (!trace)
                return 2;
            puts("OK");
        } else if (!strcmp(line, "endtrace")) {
            fclose(trace);
            trace = nullptr;
            puts("OK");
        } else if (!strcmp(line, "detach")) {
            detach();
            puts("OK");
        } else
            puts(command(line + (line[0] == '!'), line[0] == '!'));
        fflush(stdout);
    }
}
