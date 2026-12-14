/* Host-only: exercise the exact, unchanged T029 comparator on a real model
   J4 and then on a deliberately mutated FAIL-shaped receipt. The mutation
   is a negative checker control, not an emitted Device frame. */
#define main mm2_restore_baseline_entry
#include "host_main.c"
#undef main

int main(void) {
    static test_state t;
    if (!baseline(&t) || !positive(&t, false, false, false) ||
        !compare(&t, 4, &t.got[4])) return 1;

    receipt failed = t.got[4];
    failed.w[O_phase] = MM2_P_FAIL;
    failed.w[O_liveG] = 0;
    failed.w[O_fault] = 1;
    failed.w[O_admitOrder] = 0;
    if (compare(&t, 4, &failed)) {
        fputs("FAIL: accepted postmortem as clean J4\n", stderr);
        return 1;
    }
    puts("PASS: clean fake J4 accepted; FAIL with no live binding/admit rejected");
    return 0;
}
