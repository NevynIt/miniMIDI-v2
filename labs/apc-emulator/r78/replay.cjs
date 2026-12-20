// Read the portable R61 handoff independently of its authoring script.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const { createHash } = require("node:crypto");
const make = require("../build/r78/engine.js");
require("../web/set/session.js");
function saveAudio(pcm) {
  const h = Buffer.alloc(44);
  h.write("RIFF");
  h.writeUInt32LE(pcm.length + 36, 4);
  h.write("WAVEfmt ", 8);
  h.writeUInt32LE(16, 16);
  h.writeUInt16LE(1, 20);
  h.writeUInt16LE(2, 22);
  h.writeUInt32LE(48000, 24);
  h.writeUInt32LE(192000, 28);
  h.writeUInt16LE(4, 32);
  h.writeUInt16LE(16, 34);
  h.write("data", 36);
  h.writeUInt32LE(pcm.length, 40);
  fs.writeFileSync("build/Night-8.wav", Buffer.concat([h, pcm]));
}
(async () => {
  const replay = JSON.parse(fs.readFileSync(process.argv[2] || "web/set/r61.json"));
  assert.equal(replay.format, "APC R78 / 1");
  const h = NightSet(await make());
  let count = 0,
    packets = 0;
  for (const take of replay.examples) {
    h.boot(take.boot === "seed NIGHT 8");
    let now = 0;
    const samples = [];
    for (const step of take.steps) {
      const at = Array.isArray(step) ? step[0] : step.frame;
      assert(at >= now && at % 64 === 0);
      while (now < at) {
        const n = Math.min(32, (at - now) / 64);
        const pcm = h.render(n);
        if (take.name === "Factory score") samples.push(Buffer.from(pcm.slice().buffer));
        now += n * 64;
      }
      if (Array.isArray(step)) {
        packets++;
        h.input(step[1], step.slice(2), at / 48);
        continue;
      }
      const s = h.read();
      for (const [key, value] of Object.entries(step.expected))
        assert.deepEqual(s[key], value, step.check + " / " + key);
      assert.deepEqual(s.lines, step.oled);
      assert.equal(createHash("sha256").update(s.pixels).digest("hex"), step.oledSHA256);
      const lights = [];
      for (let i = 0; i < 384; i += 3) if (s.leds[i + 2]) lights.push([...s.leds.slice(i, i + 3)]);
      assert.deepEqual(lights, step.lamps);
      count++;
    }
    if (samples.length) {
      const pcm = Buffer.concat(samples);
      assert.equal(pcm.length, 737280 * 4);
      assert.equal(
        createHash("sha256")
          .update(new Int16Array(pcm.buffer, pcm.byteOffset, pcm.length / 2).filter((_, i) => !(i % 2)))
          .digest("hex"),
        require("./results.json").night
      );
      saveAudio(pcm);
    }
  }
  console.log(
    "Portable R61 replay",
    replay.examples.length,
    "cases,",
    packets,
    "MIDI packets,",
    count,
    "OLED and LED checks"
  );
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
