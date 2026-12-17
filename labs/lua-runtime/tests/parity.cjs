const { execFileSync } = require("node:child_process");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const create = require("../build-web/workbench.js");
const run = (...args) => execFileSync("build/console", args);
(async () => {
  const m = await create(),
    cmd = m.cwrap("command", "number", ["number", "string", "number"]);
  let time = 0;
  function step(i, s, k = 0) {
    cmd(i, s, k);
    let stop = time + 5000;
    while (m._stat(60 + i) && time < stop) m._tick(++time, 16);
    assert(!m._stat(60 + i));
    return m.UTF8ToString(m._pull(i));
  }
  function image() {
    const p = m._info(2);
    return Buffer.from(m.HEAPU8.slice(p, p + m._bytes()));
  }
  const samples = fs
    .readdirSync("examples")
    .filter((x) => x.endsWith(".lua") && !["sweep.lua", "chaos.lua"].includes(x));
  for (let sample of samples) {
    m._reset(1);
    let command = "run /flash/" + sample;
    const actual = step(0, command);
    assert(!m._stat(5), actual);
    assert(!m._stat(0));
    const stdout = run("--cmd", command, "--export", "build/native.mml").toString();
    if (sample !== "probe.lua") assert.equal(actual, stdout);
    const a = fs.readFileSync("build/native.mml"),
      b = image();
    assert.deepEqual(b, a, "wire mismatch on " + sample);
    let p = m._malloc(a.length);
    m.HEAPU8.set(a, p);
    assert(m._importImage(p, a.length));
    m._free(p);
    fs.writeFileSync("build/browser.mml", b);
    run("--image", "build/browser.mml", "--export", "build/again.mml");
    assert.deepEqual(fs.readFileSync("build/again.mml"), b);
  }
  m._reset(1);
  cmd(0, "mm.sleep(30); print('still here')", 2);
  cmd(1, "error('only here')", 2);
  cmd(2, "local a=string.rep('x', 24000)", 2);
  while (m._tick(++time, 8)) assert(time < 10000);
  assert(m._stat(70) > 0 && m._stat(71) === -1 && m._stat(72) > m._stat(70));
  assert.equal(m.UTF8ToString(m._pull(0)), "still here\n");
  assert.match(m.UTF8ToString(m._pull(1)), /only here/);
  assert(!m._stat(0));
  m._reset(1);
  for (let i = 0; i < 3; i++) {
    step(i, "lua");
    step(i, "x=" + i);
  }
  cmd(1, "while true do end", 0);
  assert.equal(step(2, "?x"), "2\n");
  assert.equal(step(0, "?x"), "0\n");
  assert(m._stat(61));
  m._stop(1);
  m._stop(0);
  m._stop(2);
  m._pull(0);
  assert.equal(m._stat(0), 0);
  for (let i = 0; i < 200; i++) {
    const output = step(
      0,
      i % 2 ? 'error("intentional")' : 'assert(mm.lua.compile("I"):size({3})==4)',
      2,
    );
    assert.equal(!!output, i % 2 === 1, JSON.stringify({ i, output }));
    assert.equal(m._stat(0), 0);
  }
  for (let s of [
    'mm.lua.compile("<99>")',
    'mm.lua.compile("P")',
    'mm.lua.compile("B"):unpack("")',
    "mm.midi.send(0,1,1,1)",
    'string.rep("j",1000000)',
    "while true do end",
  ]) {
    assert.match(step(0, s, 2), /ERR/);
    assert(!m._stat(0));
  }
  m._reset(1);
  step(0, "run /flash/orbit.lua");
  step(0, "run /flash/glass.lua");
  run(
    "--cmd",
    "run /flash/orbit.lua",
    "--cmd",
    "run /flash/glass.lua",
    "--wav",
    "build/native.wav",
    "1",
  );
  const audio = fs.readFileSync("build/native.wav");
  let peak = 0,
    diff = 0;
  for (let block = 0; block < 750; block++) {
    const ptr = m._render(1) / 4;
    for (let i = 0; i < 64; i++) {
      let x = Math.trunc(m.HEAPF32[ptr + i] * 32767);
      peak = Math.max(peak, Math.abs(x));
      diff = Math.max(diff, Math.abs(x - audio.readInt16LE(44 + 2 * (block * 64 + i))));
    }
  }
  console.log(
    samples.length,
    "portable image exchanges, 48,000 DSP samples · peak",
    peak,
    "largest PCM16 delta",
    diff,
  );
  assert(peak > 1000 && diff <= 1 && !m._stat(7));
})().catch((e) => {
  console.error(e.message.slice(0, 500));
  process.exit(1);
});
