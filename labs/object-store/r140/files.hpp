#include "client.hpp"
#include "phrase.hpp"
#include "paced.hpp"
static files::Client app;
static files::Shield fence;
static files::Phrase music;
static files::Paced pace;
static bool batch(unsigned rep, unsigned load, unsigned kind) {
  bool ok = app.run(disk, kind, load, kind == 6 ? &fence : nullptr);
  disk.enabled = false;
  say("RUN ok=%u kind=%u rows=%u crc=%08x error=%u failures=%u writes=%u "
      "syncs=%u stack=%u",
      ok, kind, app.count, app.digest, unsigned(app.v.err), app.bad,
      disk.sectorWrites, disk.flushes, stackUsed());
  for (unsigned i = 0; i < app.count; i++) {
    if (!disk.poll())
      return false;
    auto &r = app.rows[i];
    say("ROW %u,%u,%u,%u,%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", rep, load, kind, i,
        r.op, r.offset, r.requested, r.bytes, r.us, r.driver, r.span, r.gap,
        r.blocks, r.missed, r.error);
  }
  return ok;
}
#if defined(MODE_audit)
static const char action[] = "audit";
#elif defined(MODE_save)
static const char action[] = "save-tide";
#else
static const char action[] = "compare";
#endif
static bool run() {
  markStack();
  if (!disk.start())
    return false;
#if defined(MODE_audit) || defined(MODE_save)
  if (!audit(app.v, fence, true, 6177) || fence.need != 51)
    return false;
#ifdef MODE_save
  disk.permit = [](unsigned l, const uint8_t *p, unsigned n) {
    return fence.permitted(disk, l, p, n);
  };
  disk.enabled = true;
  if (!batch(0, 0, 6) || !fence.added || !disk.start() || !batch(0, 0, 7) ||
      !audit(app.v, fence, false, 6126))
    return false;
#endif
#else
  if (!audit(app.v, fence, false, 6126))
    return false;
  for (unsigned rep = 1; rep <= 2; rep++)
    for (unsigned load = 0; load <= 1; load++)
      for (unsigned k = 0; k <= 5; k++)
        if (!batch(rep, load, k))
          return false;
  if (!app.v.mount(disk) || !music.play(app.v, [](const void *, size_t) {}))
    return false;
  app.v.detach();
  say("PHRASE crc=%08x peak=%u pages=%u missed=%u", music.crc, music.peak,
      music.pages, music.miss);
  if (music.crc != 0xd0b8ddb6)
    return false;
  for (unsigned pages : {2, 8, 2, 8, 8}) {
    if (!pace.play(disk, pages, app.v, app.f[0]))
      return false;
    say("PACE pages=%u prefill_us=%u elapsed_us=%u refills=%u frames=%u "
        "blocks=%u crc=%08x underruns=%u silent_frames=%u low_bytes=%u "
        "missed=%u gap_us=%u worst_read_us=%u",
        pages, pace.startup, pace.elapsed, pace.refills, pace.used / 6,
        pace.blocks, pace.crc, pace.underruns, pace.lost / 6, pace.low,
        pace.miss, pace.gap, pace.worst);
  }
#endif
  say("TOTAL stack=%u sectors=%u writes=%u", stackUsed(), disk.sectorReads,
      disk.sectorWrites);
  return true;
}
