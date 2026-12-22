#include "pico/stdlib.h"
#include "steps.h"
#include "tusb.h"
#include <stdio.h>

// A note triggers one finite buffer. No DAC, host PCM stream or free-running
// clock.
enum { FRAMES = 12000 };
static int16_t samples[FRAMES];
static unsigned used, key, velocity, notes, channel, stops, peak, worst;
static uint32_t phase;
static bool busy;
bool rendering(void) { return busy; }
static void stop(void) {
  busy = false;
  used = peak = velocity = 0;
  memset(samples, 0, sizeof samples);
  stops++;
}
void service_tick(void) {
  tud_task_ext(0, false);
  uint8_t packet[4];
  for (int i = 0; i < 8 && tud_midi_available() && tud_midi_packet_read(packet);
       i++) {
    unsigned type = packet[1] >> 4, ch = packet[1] & 15, k = packet[2],
             v = packet[3];
    if (packet[0] != type || k > 127 || v > 127)
      continue;
    if (type == 9 && v) {
      key = k;
      velocity = v;
      channel = ch;
      phase = used = peak = worst = 0;
      busy = true;
      notes++;
    } else if ((type == 8 || type == 9) && k == key && ch == channel)
      stop();
    else if (type == 11 && (k == 120 || k == 123))
      stop();
  }
  if (!busy)
    return;
  uint32_t start = time_us_32();
  for (unsigned n = 0; n < 48; n++) {
    int a = phase >> 16;
    int tri = (a < 32768 ? a : 65535 - a) - 16384;
    int env = used < 240 ? used * 48 : FRAMES - used;
    int y = (tri * (int)velocity / 256) * env / FRAMES;
    samples[used++] = (int16_t)y;
    unsigned level = y < 0 ? -y : y;
    if (level > peak)
      peak = level;
    phase += steps[key];
  }
  if (used == FRAMES)
    busy = false;
  unsigned elapsed = time_us_32() - start;
  if (elapsed > worst)
    worst = elapsed;
}
bool voice_command(const char *s, char *out, size_t cap) {
  unsigned long i;
  if (!strcmp(s, "clear")) {
    stop();
    strcpy(out, "OK clear\n");
  } else if (!strcmp(s, "voice"))
    snprintf(out, cap,
             "VOICE notes=%u key=%u velocity=%u frames=%u peak=%u busy=%u "
             "stops=%u worst_us=%u\n",
             notes, key, velocity, used, peak, busy, stops, worst);
  else if (sscanf(s, "pcm %lu", &i) == 1) {
    if (busy || i >= FRAMES / 240)
      strcpy(out, "ERR pcm\n");
    else {
      unsigned n = 0;
      for (unsigned j = 0; j < 240; j++) {
        unsigned v = (uint16_t)samples[i * 240 + j];
        for (int shift = 12; shift >= 0; shift -= 4)
          out[n++] = "0123456789abcdef"[(v >> shift) & 15];
      }
      strcpy(out + n, "\n");
    }
  } else
    return false;
  return true;
}
