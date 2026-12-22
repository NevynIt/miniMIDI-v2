// Exercise the shipped application endpoint using a deterministic audio clock.
const fs = require("node:fs"),
  assert = require("node:assert/strict");
const html = fs.readFileSync("artifacts/miniMIDI-Studio.html", "utf8");
const assets = JSON.parse(html.match(/id="x1-assets" type="application\/json">(.*?)<\/script>/)[1]);
const endpoint = Function(
  html.split('<script id="x1-device">')[1].split("</script>")[0] + ";return crossingEndpoint",
)()(assets);
const read = (name) => fs.readFileSync("build/r168/r164/build/" + name);
const send = (...args) => {
  const reply = endpoint.dispatch(args);
  assert(!reply.error, args[0] + " " + reply.error);
  return reply;
};
function open(data) {
  send("begin", data.length);
  for (let i = 0; i < data.length; i += 510) send("write", i, data.subarray(i, i + 510).toString("base64"));
  return endpoint.dispatch(["open"]);
}
function download(name, n) {
  const blocks = [];
  for (let i = 0; i < n; i += 4096) blocks.push(Buffer.from(send("read", name, i).part, "base64"));
  return Buffer.concat(blocks);
}
const save = () => download("save", send("save").save);
const state = () => send("state");
const tick = (n) => {
  const blocks = [];
  for (let i = 0; i < n; i += 480) blocks.push(...endpoint.render(Math.min(480, n - i)));
  return Int16Array.from(blocks);
};
const key = (note, velocity) => send("midi", 101, state().tickets[101], velocity ? 144 : 128, note, velocity);
const fixture = Buffer.from(assets.project, "base64");
const s = open(fixture);
assert.equal(s.state[0], 1);
assert.equal(Object.keys(s.tickets).length, 6);
assert(!tick(48).some(Boolean));
assert(endpoint.dispatch(["attach", 101]).error);
assert.equal(s.main, state().main);
console.log("1 Quiet start, Main", s.main, "6 roles, duplicate refused, Player", s.size, "bytes");
key(60, 101);
assert(tick(256).some(Boolean));
key(60, 0);
send("sound", 10, -1);
send("sound", 2, -1);
key(62, 95);
tick(480);
assert.equal(state().state[0], 515);
const refused = endpoint.dispatch(["sound", 3, -1]).error;
assert(refused && tick(480).some(Boolean));
assert.equal(state().state[0], 515);
assert(open(fixture.subarray(0, 32)).error && tick(256).some(Boolean));
send("midi", 101, s.tickets[101], 176, 64, 127);
send("detach", 101, s.tickets[101]);
send("attach", 101);
assert(endpoint.dispatch(["midi", 101, s.tickets[101], 144, 60, 101]).error);
assert.equal(state().main, s.main);
console.log("2,5 Capacity:", refused, "held audio retained, bad open retained, stale ticket refused");
send("command", 3, 1);
for (const i of [3, 4, 7, 8, 31, 0, 23, 2]) {
  send("command", 6, i);
  const a = state(),
    [left, right] = a.panels.map((p) => Buffer.from(p.lights, "base64"));
  assert.equal(a.head & 255, i);
  assert.equal(a.panels[0].beat, i >> 2);
  assert.equal(left[4 * (32 + (i >> 2)) + 3], 3);
  assert.equal(left[4 * ((i % 4) * 8 + 2) + 3], 3);
  assert.equal(right[4 * (8 + i) + 3], 3);
}
send("command", 3, 0);
send("tap", 103, 6);
assert.equal(state().panels[0].beat, 6);
console.log("3 Applied Steps and Detail LEDs at 4/5/8/9/32/1/24/3, stopped beat index 6");
send("command", 1, 0);
assert(!tick(1024).some(Boolean));
send("command", 2, 0);
open(fixture);
send("command", 4, 3);
send("edit", 1);
key(66, 110);
tick(18000);
key(66, 0);
tick(30000);
assert.equal(state().state[5], 1);
assert(!(state().tape & 2));
send("command", 5, 0);
send("sound", 1, -2);
send("command", 5, 1);
const take = tick(48000);
assert(take.some(Boolean));
send("sound", 3, 4);
send("edit", 2);
send("midi", 101, state().tickets[101], 146, 62, 107);
tick(20000);
send("midi", 101, state().tickets[101], 130, 62, 0);
tick(28000);
send("command", 5, 0);
send("sound", 3, -2);
assert.equal(state().parent, 1);
const project = save();
assert.equal(open(project).state[5], 2);
send("command", 5, 1);
const dub = tick(48000);
assert(dub.some(Boolean) && !dub.every((v, i) => v === take[i]));
send("edit", 3);
send("command", 5, 1);
assert.deepEqual(tick(48000), take);
console.log("4 Live record, free, overdub, reopen and undo preserved all 48000 stereo frames");
const result = send("replay");
for (const [key, file] of Object.entries({ pcm: "take.pcm", events: "events.bin", after: "After.mmp" })) {
  assert(download(key, result[key]).equals(read(file)), key);
}
assert.equal(open(read("After.mmp")).gen, 3);
assert.equal(open(read("Missing.mmp")).error, "Dusk.wav");
assert.equal(state().gen, 3);
send("sound", 1, 6);
const hybrid = save();
fs.writeFileSync("build/r168/hybrid.mmp", hybrid);
assert(hybrid.equals(read("Return.mmp")), "Hybrid export differs");
console.log("6 Missing Dusk.wav retained g3, exact g4 Hybrid export", hybrid.length);
open(fixture);
for (let page = 0; page <= 14; page++) {
  if (page === 13) continue;
  send("page", 0, page);
  assert.equal(state().panels[0].page, page);
  assert.equal(state().panels[1].page, 11);
}
send("edit", 9, 36, 61, 1, 63);
send("edit", 8, 2, 192);
send("edit", 7, 1, 5);
const restored = open(save());
assert.equal(restored.profile, 36 | (61 << 8) | (1 << 16) | (63 << 24));
assert.equal(restored.gains[2], 192);
assert.equal(restored.routes[1], 5);
send("begin", 32);
assert(endpoint.dispatch(["write", 1, "AAAA"]).error);
assert(endpoint.dispatch(["open"]).error);
assert.equal(state().gen, restored.gen);
console.log(
  "14 surface pages, independent Detail, 61 keys, pedal, split, gain and MIDI route persisted. Partial transfer rejected.",
);
