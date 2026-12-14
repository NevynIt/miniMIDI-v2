#include "slice1_assembly.h"

int main(void) {
    static mm1_assembly app;
    if (mm1_start(&app, mm1_base_main_rule()) != MM_BOOT_READY) {
        for (;;) {} /* Boot failed; no USB service, retry or alternate route. */
    }
    for (;;) mm1_tick(&app);
}
