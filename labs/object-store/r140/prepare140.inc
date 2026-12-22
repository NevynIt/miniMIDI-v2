// The same new-file firewall, separately budgeted for the R142 manifest.
static files::BankShield bank;
static unsigned update;
static void progress() {
  if (!tud_cdc_connected() || tud_cdc_available())
    aborting = true;
  unsigned t = now();
  if (int32_t(t - update) < 0)
    return;
  update = t + 1000000;
  char buf[100];
  int n =
      snprintf(buf, sizeof buf, "PROGRESS index=%u read=%u written=%u gap=%u\n",
               job.index, job.readBytes, job.sentBytes, disk.gap);
  if (tud_cdc_write_available() >= unsigned(n)) {
    tud_cdc_write(buf, n);
    tud_cdc_write_flush();
    ++disk.progress;
  }
}
static bool convert() {
  if (!audit(vol, bank, true, 6126) || bank.need != 110 ||
      !job.pathFor(BANK_ID) || strcmp(job.path, BANK_DIR) || !vol.mount(disk) ||
      !job.source(vol))
    return false;
  vol.detach();
  say("TIDE keys=36-90 roots=60,66,72,78,84 files=13 bytes=%u reserved=%u "
      "free=%u fresh=1",
      r142::estimate(), bank.need * bank.csize * 512, bank.free);
  char cmd[48];
  if (!line(cmd, sizeof cmd, 90000) || strcmp(cmd, "Prepare Tide " BANK_DIR) ||
      !disk.same())
    return false;
  disk.permit = [](unsigned l, const uint8_t *p, unsigned n) {
    return bank.permitted(disk, l, p, n);
  };
  disk.enabled = true;
  disk.service = progress;
  disk.gap = 0;
  unsigned start = update = disk.last = now();
  bool saved = vol.mount(disk, true) && bank.reserve(vol) &&
               job.prepare(vol, BANK_ID) && !vol.handles && bank.added &&
               disk.flush();
  disk.enabled = false;
  vol.detach();
  unsigned end = now(), gap = disk.gap;
  if (!saved) {
    say("FAILED index=%u error=%u", job.index, unsigned(vol.err));
    return false;
  }
  bool pass = disk.start() && vol.mount(disk) && verify();
  unsigned checked = now();
  vol.detach();
  disk.service = nullptr;
  bool healthy = pass && audit(vol, bank, false, 6016);
  say("BANK ok=%u files=%u syncs=%u read=%u written=%u prepare_us=%u "
      "verify_us=%u audit_us=%u progress=%u gap=%u stack=%u scratch=%u card=%u "
      "fence=%u",
      healthy, job.index, unsigned(disk.flushes), job.readBytes, job.sentBytes,
      end - start, checked - end, now() - checked, disk.progress, gap,
      stackUsed(), unsigned(sizeof job.work), unsigned(sizeof job),
      unsigned(sizeof bank));
  verified = healthy;
  return verified && vol.mount(disk) && !disk.writable();
}
