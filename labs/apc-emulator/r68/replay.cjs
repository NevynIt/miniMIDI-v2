// R61 can replay the downloaded artifact without a DOM or a MIDI device.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const { start, ports } = require("./runner.cjs");
async function replay(data) {
  assert.equal(data.format, "miniMIDI-R68-v1");
  assert.deepEqual(data.ports, ports);
  let midi = 0,
    checks = 0,
    events = 0;
  for (const example of data.cases) {
    const r = await start();
    let seen = 0;
    for (const expected of example.checkpoints) {
      while (seen < expected.after) {
        const e = example.events[seen++];
        r.run(e);
        events++;
        if (e.bytes) midi++;
      }
      r.until(expected.atMs);
      assert.deepEqual(r.checkpoint(expected.label), expected, example.name + " / " + expected.label);
      checks++;
    }
    assert.equal(seen, example.events.length);
    assert.deepEqual(r.midi(), example.midi, example.name);
    assert.equal(r.count("launch"), 0);
    assert.equal(r.state().dropped, 0);
    assert.deepEqual(r.state().held, [0, 0]);
    assert.deepEqual(r.state().pedals, [false, false]);
  }
  console.log(
    "R68 → R61 · " +
      data.cases.length +
      " cases · " +
      midi +
      " MIDI packets · " +
      (events - midi) +
      " host events · " +
      checks +
      " checkpoints · no launches, drops, notes or pedals left on"
  );
}
replay(
  JSON.parse(fs.readFileSync(process.argv[2] || __dirname + "/../web/map/replay.json", "utf8"))
).catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
