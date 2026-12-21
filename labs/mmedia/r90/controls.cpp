// One writer per instance. The UI supplies the observed revision for absolute
// edits. APC relative steps apply to the latest readback. No heap, callbacks or
// MIDI I/O.
static unsigned serial, values[3];
extern "C" {
unsigned revision() { return serial; }
unsigned value(unsigned k) { return k < 3 ? values[k] : 128; }

bool restore(unsigned rev, unsigned heat, unsigned tone, unsigned level) {
  if (!rev || rev > 0x7fffffffu || (heat | tone | level) > 127)
    return false;
  serial = rev;
  values[0] = heat;
  values[1] = tone;
  values[2] = level;
  return true;
}

bool change(unsigned expected, unsigned heat, unsigned tone, unsigned level) {
  if (expected != serial || !serial)
    return false;
  if (heat == values[0] && tone == values[1] && level == values[2])
    return true;
  return restore(serial + 1, heat, tone, level);
}

// R68 Voice on cable 1. K8, the keybed, sustain and page switches pass
// untouched.
bool turn(unsigned cable, unsigned status, unsigned cc, unsigned data) {
  if (cable != 1 || status != 0xb0 || cc < 48 || cc > 50 ||
      (data != 1 && data != 127))
    return false;
  unsigned v[] = {values[0], values[1], values[2]};
  auto &n = v[cc - 48];
  if (data == 1 && n < 127)
    ++n;
  if (data == 127 && n > 0)
    --n;
  return change(serial, v[0], v[1], v[2]);
}
}
