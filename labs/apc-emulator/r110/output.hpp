// Included in rack. Only OUT alt 1. No input and no local GPIO audio.
// A local mk2 can request a finite take without a CDC client. Native
// injections must keep the original R112 dead-man heartbeat throughout.
static unsigned owner;
static bool begin(unsigned ms, unsigned local, bool score) {
  if (ms < 200 || ms > 16500 || opened || closeFail || live136::engine.panic ||
      !card || !hub || (!local && !tud_cdc_connected()) || !tuh_mounted(card) ||
      (profile & 5) != 5) {
    return false;
  }
  auto epoch = travel::sink.stamp().epoch;
  opened = 1;
  if (!alt(1, 1) || live136::engine.panic ||
      travel::sink.stamp().epoch != epoch) {
    stopCard();
    return false;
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
  owner = local;
  iso.mode = 1;
  if (score)
    travel::scheduled = 1;
  return true;
}
// Host tokens are odd while connected. Repurpose bit zero in the
// mailbox for the SHOW request, then restore and check the whole session.
Origin sourceOf(unsigned token) { return Origin((token & 15u) >> 1); }
void panelRequest() {
  unsigned a = travel::arm.exchange(0);
  if (!a)
    return;
  auto source = sourceOf(a);
  if (host.session(source) != (a | 1u))
    return;
  if (opened)
    stopCard();
  else
    begin(16050, r96::panel(source) ? a | 1u : 0, a & 1u);
}
