#include "bios.h"
static bios_owner owner;
static bios_work pool;
static b205 boot;
static unsigned releases, fault, ticks, headless;
static uint8_t screen[32], color[3];
static fw_clock clk;
static void nop(void *p) { (void)p; }
static int serial(void *p) {
  (void)p;
  return 1;
}
static const b205_profile *resident(void *p) {
  static const b205_profile bad = {0, 1, 2, 32, 1, 0};
  return p ? &bad : 0;
}
static void release(void *ctx, bios_work *w) {
  (void)ctx;
  if (w != &pool || owner.work || !owner.retired || w->input.online ||
      w->input.buttons || w->oled.active.id || w->oled.pending.id ||
      w->rgb.active.id || w->rgb.pending.id)
    fault = 1;
  releases++;
  for (unsigned i = 0; i < sizeof pool; i++)
    ((unsigned char *)w)[i] = 0xa5;
}
static int begin(void) {
  px_view oled = {screen, 32, 32, 32, 8, PX_PAGE, 0},
          rgb = {color, 3, 3, 1, 1, PX_RGB, 0};
  return bios_begin(&owner, &pool, &boot, headless ? 0 : 1,
                    headless ? 0 : &oled, headless ? 0 : &rgb);
}
static unsigned digest(void) {
  unsigned h = 0;
  for (unsigned i = 0; i < 32; i++)
    h = h * 33 + screen[i];
  for (unsigned i = 0; i < 3; i++)
    h = h * 33 + color[i];
  return h & 0x7fffffff;
}
const char *step(unsigned a) {
  const char *reply = "idle";
  if (a < 3) {
    owner = (bios_owner){0};
    clk = (fw_clock){0, 48000, 32};
    headless = a == 2;
    releases = ticks = fault = 0;
    for (unsigned i = 0; i < 32; i++)
      screen[i] = 0;
    for (unsigned i = 0; i < 3; i++)
      color[i] = 0;
    b205_hal h = {a == 1 ? &pool : 0, nop, serial, resident, nop};
    reply = b205_boot(&boot, h, 2, 0);
    if (!begin())
      fault = 1;
  } else if (a == 3 || a == 4 || a == 5 || a == 6 || a == 15 || a == 16) {
    hc_report r = {.session = a == 15 ? 2 : 1,
                   .kind = a == 16            ? HC_DEVICE
                           : a == 5 || a == 6 ? HC_BUTTON
                                              : HC_ENCODER,
                   .x = a == 4   ? -1
                        : a == 6 ? 0
                                 : 1};
    reply = bios_input(&owner, &clk, r);
  } else if (a == 7 || a == 8) {
    for (unsigned i = 0; i < (a == 7 ? 1 : 8); i++)
      ticks += bios_tick(&owner);
  } else if (a == 9)
    reply = bios_handoff(&owner, release, 0) ? "released" : "blocked";
  else if (a == 10)
    reply = begin() ? "acquired" : "blocked";
  else if (a >= 11 && a <= 14) {
    const char *cmd[] = {"status", "next", "select", "caps"};
    reply = bios_line(&owner, cmd[a - 11]);
  }
  if (owner.retired)
    for (unsigned i = 0; i < sizeof pool; i++)
      if (((unsigned char *)&pool)[i] != 0xa5)
        fault = 1;
  clk.first += 32;
  return reply;
}
unsigned field(unsigned k) {
  bios_work *w = owner.work;
  switch (k) {
  case 0:
    return owner.retired;
  case 1:
    return w ? w->cursor : 3;
  case 2:
    return boot.plan;
  case 3:
    return releases;
  case 4:
    return ticks;
  case 5:
    return w ? w->oled.cursor : 0;
  case 6:
    return digest();
  case 7:
    return fault;
  case 8:
    return w ? sizeof pool : 0;
  case 9:
    return color[0] * 65536u + color[1] * 256u + color[2];
  case 10:
    return owner.selected;
  default:
    return k >= 16 && k < 48 ? screen[k - 16] : 0;
  }
}
#ifdef NATIVE
#include <stdio.h>
int main(void) {
  unsigned a;
  printf("Work %zu bytes, guard %zu bytes\n", sizeof pool, sizeof owner);
  while (scanf("%u", &a) == 1) {
    const char *reply = step(a);
    printf("%u|%s", a, reply);
    for (unsigned j = 0; j < 8; j++)
      printf("|%u", field(j));
    puts("");
    if (fault)
      return 1;
  }
}
#endif
