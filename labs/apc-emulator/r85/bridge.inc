// Compiled inside R20's private, identity-checked C bridge. The replay clock
// and MIDI IN queue remain separate. Any physical traffic is reported to the
// operator separately, never counted as a successful scripted gesture.
apc::bench::Trial trial;
void replay(const char *line) {
  static char text[640];
  const uint32_t begin = time_us_32();
  if (!listening || !online() || !trial.step(line))
    return reply("ERR step");
  for (unsigned start = 0; start < trial.count; start += 8) {
    unsigned k = 0;
    for (; k < 8 && start + k < trial.count; ++k) {
      out[4 * k] = 0x19;
      memcpy(out + 4 * k + 1, trial.bytes + 3 * (start + k), 3);
    }
    if (!write_usb(4 * k))
      return reply("ERR usb");
  }
  const unsigned took = time_us_32() - begin;
  snprintf(text, 32, "%u ", took);
  const unsigned n = strlen(text);
  if (!trial.report(text + n, sizeof(text) - n))
    return reply("ERR state");
  reply(text);
}
