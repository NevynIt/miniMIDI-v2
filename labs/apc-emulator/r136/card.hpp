#pragma once
#include "card.inc"
static void detach136(unsigned a) {
  if (a == rack::card || a == rack::hub) {
    iso.mode = 0;
    iso.muted = 1;
    rack::card = 0;
  }
}
static void fingerprint(unsigned a, const tusb_desc_configuration_t *d) {
  disk::desc[a] = disk::crc(d, d->wTotalLength);
  rack::discover(topology[a], reinterpret_cast<const uint8_t *>(d));
}
namespace rack {
void stopCard() {
  iso.muted = 1;
  iso.mode = 0;
  if (opened) {
    if (alt(1, 0))
      opened = 0;
    else
      ++closeFail;
  }
}
void poll() {
  if (iso.mode) {
    uint8_t c;
    if (tud_cdc_peek(&c) && (c == '*' || c == '!')) {
      tud_cdc_read_char();
      if (c == '!' || !tud_cdc_connected()) {
        iso.muted = 1;
        live136::engine.action = 1;
      } else
        iso.lease = time_us_32() + 400000;
    }
    if (!tud_cdc_connected())
      iso.muted = 1;
  }
}
void idle() {
  if (opened && !closeFail && (!iso.mode || iso.muted))
    stopCard();
}
bool command(const char *s) {
  unsigned ms;
  if (!strcmp(s, "iso"))
    info();
  else if (!strcmp(s, "mute")) {
    stopCard();
    info();
  } else if (numbers(s, "card", ms)) {
    if (ms < 200 || ms > 8000 || opened || closeFail || live136::engine.panic || !card || !hub ||
        !tud_cdc_connected() || !usb || !tuh_mounted(card) || (profile & 5) != 5) {
      say("ERR disabled");
      return true;
    }
    opened = 1;
    if (!alt(1, 1)) {
      stopCard();
      say("ERR interface");
      return true;
    }
    memset((void *)&iso, 0, sizeof iso);
    iso.addr = card;
    iso.limit = ms;
    iso.lease = time_us_32() + 400000;
    iso.minGap = 1000000;
    iso.minDepth = ringSize;
    iso.hash = 2166136261u;
    iso.start = 2;
    iso.wait = 40;
    iso.mode = 1;
    info();
  } else
    return false;
  return true;
}
} // namespace rack
