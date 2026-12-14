#include "assembly.h"

int main(void) {
    static mm2_assembly app;
    if (!mm2_boot(&app)) {
        for (;;) {} /* fail closed */
    }
    for (;;) mm2_tick(&app);
}
