// The same host API drives real panel packets, walkthrough shortcuts and the offline replay.
globalThis.NightSet = (m) => {
  const fields = (
    "page choosing mode selected loading split low high kit ember first main lower upper drums band " +
    "pedal down playing paused recording armed panic position halo queued launches launchAt events rows " +
    "reed bells pocket soft attacks voices steals clips starved missing dropped verified preload dirty revision count commits recalls " +
    "meter peak hits lastVoice lastVelocity fallback overflow program shift frames broken clock start held"
  ).split(" ");
  const label = (n) => m.UTF8ToString(m._labelSet(n));
  const read = () => {
    const ptr = m._readSet() >>> 2;
    const s = Object.fromEntries(fields.map((k, i) => [k, m.HEAP32[ptr + i]]));
    const lamps = m._ledSet(),
      screen = m._oledSet();
    s.leds = m.HEAPU8.slice(lamps, lamps + 384);
    s.pixels = m.HEAPU8.slice(screen, screen + 1024);
    s.lines = [40, 41, 42, 43].map(label);
    [s.message, s.name, s.boot, s.kitName, s.left, s.right] = [44, 45, 46, 47, 48, 49].map(label);
    s.directory = Array.from({ length: s.count }, (_, i) => label(50 + i));
    return s;
  };
  return {
    read,
    label,
    boot: (fresh) => {
      if (!m._startSet(+fresh))
        throw new Error("Cannot verify the selected folder on this virtual card.");
    },
    card: () => m.HEAPU8.subarray(m._card(), m._card() + (8 << 20)),
    input: (port, bytes, ms) => m._inputSet(port, ...bytes, Math.floor(ms)),
    cancel: (note = 128) => m._cancelSet(note),
    render: (blocks) => {
      if (!Number.isInteger(blocks) || blocks < 1 || blocks > 32) throw new RangeError("1–32 blocks");
      const at = m._audioSet(blocks) >>> 1;
      return m.HEAP16.subarray(at, at + 128 * blocks);
    },
  };
};
