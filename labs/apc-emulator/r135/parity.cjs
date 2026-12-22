const assert = require("node:assert/strict");
const create = require("../web/r135/library.js");
const replay = require("../web/r135/replay.json");
const table = Array.from({ length: 256 }, (_, i) => {
  let w = i;
  for (let j = 0; j < 8; j++) w = (w >>> 1) ^ (w & 1 ? 0xedb88320 : 0);
  return w;
});
function update(data, state = -1) {
  for (const byte of data) state = table[(state ^ byte) & 255] ^ (state >>> 8);
  return state;
}
const crc = (x) => (~x >>> 0).toString(16).padStart(8, "0");
async function compare(screen) {
  const m = await create();
  m._init();
  if (screen) m._fault(5, screen);
  let time = 0,
    pcm = -1,
    checks = 0,
    messages = 0;
  for (const [frame, kind, ...args] of replay.events) {
    assert.ok(frame >= time && frame % 48 === 0);
    while (time < frame) {
      const n = Math.min(frame - time, 1920);
      const ptr = m._render(n);
      pcm = update(m.HEAPU8.subarray(ptr, ptr + 4 * n), pcm);
      time += n;
    }
    if (kind === 0) {
      assert.equal(m._input(...args), 1);
      ++messages;
    }
    if (kind === 1 && !(screen && args[0] === 5)) m._fault(...args);
    if (kind === 2) {
      const [label, ...expected] = args;
      const lights = Uint32Array.from({ length: 55 }, (_, i) => m._lamp(i));
      const oled = m._oled();
      if (screen) expected[1] = crc(update(new Uint8Array(1024)));
      assert.deepEqual(
        [
          crc(pcm),
          crc(update(m.HEAPU8.subarray(oled, oled + 1024))),
          crc(update(new Uint8Array(lights.buffer))),
          ...[4, 10, 12, 6, 13, 22].map((i) => m._state(i)),
        ],
        expected,
        label,
      );
      ++checks;
    }
  }
  assert.equal(crc(pcm), replay.crc32);
  if (screen) assert.ok(m._state(15) > 0 && !m._state(14));
  console.log(
    "Native ↔ WASM ·",
    ["replay", "absent", "stuck"][screen],
    "OLED ·",
    messages,
    "MIDI messages ·",
    checks,
    "matching light, state and stereo checkpoints ·",
    time,
    "frames ·",
    crc(pcm),
  );
}
(async () => {
  for (const screen of [0, 1, 2]) await compare(screen);
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
