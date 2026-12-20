// Optional Studio commands. The complete worker and both firmware profiles use
// this same dispatcher. Only the six-voice desk is part of this experiment.
namespace studio {
namespace {
band::Transfer firstA;
}
void resetEditTransfer() { firstA.slot = 0; }

bool editCommand(const char *s, char *reply, unsigned limit, band::Transfer &t) {
  // The installed MMS1 project remains immutable during a volatile rehearsal.
  // A full cover or project recall calls factory() with the engine parked.
  if (rehearsal && (!strcmp(s, "install") || !strcmp(s, "snapshot") || !strcmp(s, "boot save") ||
                    !strncmp(s, "slot ", 5) || !strncmp(s, "bank ", 5))) {
    snprintf(reply, limit, "ERR recall a cover to finish live edits");
    return true;
  }
  if (strncmp(s, "edit ", 5))
    return false;
  unsigned arg[2] = {};
  const char *error = nullptr;
  s += 5;
  if (!strcmp(s, "on")) {
    uint32_t status[5]{};
    showStatus(status);
    if (rehearsal || status[4] || locked() || scripted() || rack.parts.size() != 6 || !band::custom.loaded())
      error = "Stop the six-voice cover and install X first";
    else if (!pauseEngine(true))
      error = "Could not enter rehearsal";
    else {
      firstA.slot = t.slot = 0;
      error = mm_r18_control(1, 0, 0, 0, nullptr, nullptr);
      if (!pauseEngine(false))
        error = "Could not resume";
    }
  } else if (!rehearsal)
    error = "Enter rehearsal first";
  else if (!strcmp(s, "status")) {
    snprintf(reply, limit, "{\"frame\":%u,\"state\":%u}", unsigned(get(editFrame)),
             unsigned(rehearsal->state()));
    return true;
  } else if (!strcmp(s, "keep")) {
    // A single extra packet suffices. For pairs receive A first and use
    // Studio's regular upload buffer for X. Detachment forgets unsealed A.
    if (t.slot != 1 || !t.size || t.size != t.expected)
      error = "Incomplete A";
    else {
      firstA = t;
      t.slot = 0;
    }
  } else if (mm::match(s, "stage", arg, 1)) {
    const auto *a = arg[0] == r18::Both ? &firstA : &t;
    error = mm_r18_control(2, 0, 0, arg[0], a, &t);
    firstA.slot = t.slot = 0;
  } else if (!strcmp(s, "discard")) {
    if (!rehearsal->discard())
      error = "No unarmed stage";
  } else if (mm::match(s, "go", arg, 2) || mm::match(s, "back", arg, 2)) {
    // Count complete blocks from the next render head. A late switch is skipped.
    const auto at = uint64_t(get(editFrame)) + arg[0] * r18::N;
    if (at > UINT32_MAX)
      error = "Re-enter before frame rollover";
    else
      error = mm_r18_control(s[0] == 'b' ? 4 : 3, unsigned(at), arg[1], 0, nullptr, nullptr);
  } else
    error = "Unknown edit command";
  if (error)
    snprintf(reply, limit, "ERR %s", error);
  else
    snprintf(reply, limit, "OK");
  return true;
}
} // namespace studio
