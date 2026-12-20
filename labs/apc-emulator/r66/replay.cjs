// Replay the published artifact without a DOM, a device or recording.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const { start, ports, intervalMs } = require("./runner.cjs");
async function replay(data) {
  assert.equal(data.format, "miniMIDI-R66-v1");
  assert.deepEqual(data.ports, ports);
  let count = 0,
    checks = 0;
  for (const example of data.cases) {
    const r = await start();
    let i = 0;
    for (const { atMs, portId, bytes } of example.events) {
      assert.equal(atMs, r.events.length * intervalMs);
      r.send(portId, bytes);
      count++;
      while (example.checkpoints[i]?.after === r.events.length) {
        const expected = example.checkpoints[i++];
        assert.deepEqual(
          r.check(expected.label, !!expected.feedback),
          expected,
          example.name + " / " + expected.label
        );
        checks++;
      }
    }
    assert.equal(i, example.checkpoints.length);
    assert.deepEqual(r.keys(), example.keybedActions);
    assert.equal(r.launches(), 0);
    r.surface.dispose();
  }
  console.log(
    "R61 replay · " +
      data.cases.length +
      " cases · " +
      count +
      " MIDI packets · " +
      checks +
      " checkpoints · no scene launches"
  );
}
replay(
  JSON.parse(fs.readFileSync(process.argv[2] || __dirname + "/../web/surfaces/r66.json", "utf8"))
).catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
