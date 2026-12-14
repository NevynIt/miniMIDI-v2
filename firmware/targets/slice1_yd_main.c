#include "slice1_assembly.h"

int main(void) {
    static mm1_assembly app;
    if (!mm1_boot(&app)) {
        /* No service or fallback route if boot did not commit. */
        for (;;) {}
    }
    for (;;) mm1_tick(&app);
}
