// Digital sink only. Render the R115 PC Keys events at exact score frames.
extern "C" {
int prepare();
int message(unsigned, unsigned, unsigned);
int16_t *tick();
unsigned strikes();
unsigned dropped();
}
static void take(const char *params) {
  static bool ran;
  unsigned a, r;
  if (ran || sscanf(params, "%u %u", &a, &r) != 2 || a > 127 || r > 127 ||
      !prepare()) {
    reply("ERR take");
    return;
  }
  ran = true;
  bool ok = message(0xb2, 73, a) && message(0xb2, 72, r);
  const unsigned keys[] = {62, 65, 69, 69, 65, 72};
  unsigned crc[2] = {~0u, ~0u};
  for (unsigned t = 0; t < 2000; ++t) {
    if (t % 500 == 0 || t % 500 == 64) {
      unsigned beat = t / 500;
      bool on = t % 500 == 0;
      for (unsigned j = beat ? beat + 2 : 0; j < (beat ? beat + 3 : 3); ++j)
        ok &= message(on ? 0x92 : 0x82, keys[j], on ? (beat ? 104 : 88) : 0);
    }
    auto block = tick();
    for (unsigned i = 0; i < 96; i++) {
      unsigned &v = crc[i % 2];
      v ^= uint16_t(block[i]);
      for (unsigned b = 0; b < 16; ++b)
        v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
    }
    if (attempted)
      pump();
    else {
      watchdog_update();
      tud_task_ext(0, false);
    }
    if (aborting)
      break;
  }
  reply("TAKE ok=%u hits=%u drops=%u left=%08x right=%08x", ok && !aborting,
        strikes(), dropped(), ~crc[0], ~crc[1]);
}
