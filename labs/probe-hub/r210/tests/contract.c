#include "control.h"
#include "fixture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static fw_clock c = {0, 48000, 32};
static hc_port p;
static hc_batch b;
static hc_report report(unsigned kind, unsigned id, int x) {
  return (hc_report){p.session, 0, kind, id, x, 0, 0};
}
static hc_event input(hc_report r) {
  assert(hc_input(&p, &c, r, NULL, &b) == HC_OK && b.count == 1);
  return b.events[0];
}
static void invalid(hc_report r, hc_result rc) {
  hc_port save;
  memcpy(&save, &p, sizeof p);
  assert(hc_input(&p, &c, r, NULL, &b) == rc && !b.count &&
         !memcmp(&save, &p, sizeof p));
}
static void capacity(void) {
  assert(hc_attach(&p, 9, 1, 48000) == HC_OK);
  assert(hc_attach(&p, 9, 2, 48000) == HC_BUSY);
  for (unsigned i = 0; i < 16; i++) {
    hc_report r = report(HC_BUTTON, i, 1);
    assert(input(r).action == HC_DOWN);
    assert(hc_input(&p, &c, r, NULL, &b) == HC_OK && !b.count);
  }
  for (unsigned i = 0; i < 4; i++) {
    assert(input(report(HC_GATE, i, 1)).action == HC_DOWN);
    hc_report r = report(HC_CONTACT, i, i);
    r.touching = 1;
    r.y = 65535;
    assert(input(r).action == HC_DOWN);
  }
  invalid(report(HC_BUTTON, 16, 1), HC_INVALID);
  invalid(report(HC_CONTACT, 4, 0), HC_INVALID);
  invalid(report(HC_GATE, 4, 1), HC_INVALID);
  invalid(report(HC_AXIS, 0, -1), HC_INVALID);
  invalid(report(HC_CV, 0, 65536), HC_INVALID);
  hc_report gone = report(HC_DEVICE, 0, 0);
  gone.offset = 31;
  assert(!hc_input(&p, &c, gone, NULL, &b) && b.count == 25);
  for (unsigned i = 0; i < 24; i++) {
    hc_event e = b.events[i];
    assert(e.frame == 31 && e.device == 9 && e.session == 1 && e.synthetic &&
           e.action == HC_UP);
    assert(e.kind == (i < 16 ? HC_BUTTON : i < 20 ? HC_GATE : HC_CONTACT));
    assert(e.id == (i < 16 ? i : i % 4));
    if (i >= 20)
      assert(e.value == (int32_t)i % 4 && e.y == 65535);
  }
  assert(b.events[24].action == HC_LOST && !b.events[24].synthetic);
  invalid(gone, HC_STALE);
  assert(hc_attach(&p, 9, 1, 48000) == HC_STALE && !hc_attach(&p, 9, 2, 48000));
  invalid(report(HC_GATE, 1, 1), HC_TIME);
  c.first = 32;
  hc_report key = report(HC_BUTTON, 0, 1);
  assert(input(key).session == 2);
  key.session = 1;
  key.x = 0;
  invalid(key, HC_STALE);
  key.session = 2;
  assert(input(key).action == HC_UP);
  key.offset = 32;
  invalid(key, HC_TIME);
  c.rate = 44100;
  invalid(key, HC_TIME);
  c.rate = 48000;
  hc_report t = report(HC_CONTACT, 0, 65535);
  t.touching = 1;
  assert(input(t).action == HC_DOWN);
  t.y = 600;
  assert(input(t).action == HC_MOVE);
  t.touching = 0;
  assert(input(t).action == HC_UP);
  assert(!hc_input(&p, &c, t, NULL, &b) && !b.count);
  puts("PASS 25-event release, contacts, deduplication, stale session, bounds "
       "and clock errors");
}
static void analog(void) {
  hc_report r = report(HC_CV, 0, 0);
  hc_cal cal = {5, 0, 65535, INT32_MIN, INT32_MAX};
  assert(!hc_input(&p, &c, r, &cal, &b) && b.events[0].value == INT32_MIN);
  r.x = 65535;
  assert(!hc_input(&p, &c, r, &cal, &b) && b.events[0].value == INT32_MAX);
  cal = (hc_cal){6, 100, 300, 1000000, -1000000};
  r.x = 200;
  assert(!hc_input(&p, &c, r, &cal, &b) && !b.events[0].value &&
         b.events[0].calibration == 6);
  r.x = 301;
  assert(!hc_input(&p, &c, r, &cal, &b) && b.events[0].value == -1000000 &&
         b.events[0].clipped && b.events[0].raw == 301);
  cal.hi = 100;
  assert(hc_input(&p, &c, r, &cal, &b) == HC_INVALID && !b.count);
  assert(input(r).unit == HC_ADC && !b.events[0].calibration);
  r.kind = HC_AXIS;
  assert(hc_axis(&p, &c, r, 0, 0, &b) == HC_INVALID && !b.count);
  r.x = INT32_MAX;
  assert(!hc_axis(&p, &c, r, INT32_MIN, INT32_MAX, &b) &&
         b.events[0].value == 65535);
  r.x = -3;
  assert(!hc_axis(&p, &c, r, 0, 4095, &b) && !b.events[0].value &&
         b.events[0].clipped);
  assert(input(report(HC_REL, 0, INT32_MIN)).value == INT32_MIN);
  assert(input(report(HC_ENCODER, 1, 3)).value == 3);
  puts("PASS signed delta, full-width axis, calibrated, inverted, clipped, "
       "invalid and raw CV");
}
static void filters(void) {
  hc_bank bank = {0};
  hc_encoder q = {0};
  const uint16_t masks[] = {1, 1, 0, 0, 3, 0, 3, 3, 3, 0, 0};
  const unsigned times[] = {64,   544,  576,  1056, 1088, 1120,
                            1152, 1631, 1632, 1664, 2144};
  for (unsigned i = 0; i < sizeof masks / sizeof *masks; i++) {
    c.first = times[i] & ~31u;
    assert(!hc_buttons(&p, &bank, &c, 2, times[i] % 32, masks[i], &b));
    assert(b.count == ((i == 8 || i == 10) ? 2u : 0u));
    if (b.count)
      assert(b.events[0].id == 0 && b.events[1].id == 1 &&
             b.events[0].action == (i == 8 ? HC_DOWN : HC_UP));
  }
  int ab[] = {0, 1, 0, 1, 2, 0, 1, 3, 2};
  for (unsigned i = 0; i < sizeof ab / sizeof *ab; i++) {
    assert(!hc_quadrature(&p, &q, &c, report(HC_ENCODER, 0, ab[i]), &b));
    assert(b.count == (i == 8));
  }
  assert(b.events[0].value == 1);
  puts("PASS held-at-boot, bounce, exact 480-frame threshold, simultaneous "
       "edges and ambiguous quadrature");
}
static uint32_t pb(void *s, const fw_block *block) {
  (void)s;
  assert(!block->count);
  return block->clock.frames;
}
static uint32_t call(void *s, uint32_t x) {
  (void)s;
  return x;
}
static uint32_t rr(void *s, const fw_clock *clock) {
  hc_port *port = s;
  hc_report r = {1, clock->first % 64 ? 0 : 31, HC_GATE,
                 0, clock->first % 64 ? 0 : 1,  0,
                 0};
  assert(!hc_input(port, clock, r, NULL, &b) && b.count == 1);
  return (uint32_t)b.events[0].frame;
}
int main(void) {
  capacity();
  analog();
  filters();
  hc_port other = {0};
  assert(!hc_attach(&other, 11, 1, 44100));
  fw_entries entries = {FW_VERSION, pb, rr, call};
  fw_fixture fixture = {
      .version = 1, .rate = 44100, .first = UINT64_C(4294967264), .blocks = 3};
  fw_row rows[4];
  /* Start one block earlier so the gate rises before rollover. */
  fixture.first -= 32;
  assert(!fw_run(&entries, &other, &fixture, rows));
  assert(rows[0].rr == UINT32_MAX - 32 && rows[1].rr == UINT32_MAX - 31 &&
         rows[2].rr == 31);
  assert(b.events[0].frame == UINT64_C(4294967327) && b.events[0].device == 11);
  printf("PASS real R204 RR clock 44100 Hz over 2^32. Port=%zu bank=%zu "
         "encoder=%zu batch=%zu event=%zu bytes\n",
         sizeof p, sizeof(hc_bank), sizeof(hc_encoder), sizeof b,
         sizeof(hc_event));
}
