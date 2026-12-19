// No MIDI or USB access. Chromium renders the actual R09 device. The calling
// process decides whether to route the same feedback to a hardware endpoint.
const { chromium } = require("playwright");
const path = require("node:path");
const fs = require("node:fs");
const rl = require("node:readline");
const assert = require("node:assert/strict");
const web = (name) => path.resolve(__dirname, "../web", name);

async function start(page) {
  for (const script of [
    "apc-key-25",
    "surfaces/stock",
    "surfaces/session",
    "surfaces/controller",
    "surfaces/pages",
  ])
    await page.addScriptTag({ path: web(script + ".js") });
  await page.evaluate(async () => {
    const device = document.createElement("apc-key-25");
    document.body.append(device);
    const host = await createSurfaceSession();
    const messages = [],
      actions = [];
    function feedback(id, bytes) {
      if (id !== 1 || !device.receive(id, bytes)) throw Error("Rejected by browser");
      messages.push(bytes);
    }
    const pages = [...ApcPages.defaults];
    pages[1] = [ApcPages.steps, ApcPages.lanes];
    const c = ApcSurface.create({
      ...host,
      pages,
      feedback,
      dispatch(a) {
        actions.push(a);
        return host.dispatch(a);
      },
    });
    window.drive = ({
      inputs = [],
      output = [],
      blocks = 1,
      redraw = false,
      inspect = false,
      clear = false,
    }) => {
      for (const [port, ...bytes] of inputs) c.input(port, bytes);
      let peak = 0;
      for (let i = 0; i < blocks; i += 32) {
        const [left, right] = host.render(Math.min(32, blocks - i));
        peak = Math.max(peak, ...left, ...right);
      }
      const v = c.refresh(redraw);
      if (clear) device.clearLeds();
      for (const bytes of output) feedback(1, bytes);
      const s = v.state;
      const result = {
        feedback: messages.splice(0),
        actions: actions.splice(0),
        page: v.titles[v.index],
        peak,
        playing: s.playing,
        recorder: s.recorder,
        dropped: s.dropped,
      };
      if (inspect) {
        result.lamps = Array.from({ length: 54 }, (_, i) => i + 40).filter((n) => device.led(n));
        result.leds = Array.from({ length: 40 }, (_, i) => device.led(i));
        result.state = {
          routes: s.routes[0],
          slot: s.tracks[0].slot,
          pitch: s.tracks[0].steps[1]?.pitch,
          level: s.strips[0].level,
          send: s.strips[0].routes,
        };
      }
      return result;
    };
  });
}
async function replay(page) {
  const corner = require("../fixtures/corners.json");
  const frames = [];
  const drive = (opts) => page.evaluate((o) => window.drive(o), opts);
  await drive({ clear: true });
  const show = async (name, messages) => {
    const result = await drive({ output: messages, inspect: true });
    assert.deepEqual(result.feedback, messages);
    frames.push({ name, messages });
    return result;
  };
  for (const s of corner.steps) {
    const v = await show("corner-" + s.atMs, s.messages);
    assert.deepEqual(
      v.leds.flatMap((led, i) => (led ? [i] : [])),
      s.lit == null ? [] : [s.lit],
    );
    if (s.lit != null) assert.equal(v.leds[s.lit].color, s.color);
  }
  const grid = (fn) => Array.from({ length: 40 }, (_, i) => fn(i));
  for (let g = 0; g < 4; g++)
    await show(
      "positions-" + g,
      grid((i) => [150, i, (i % 2) + 2 * ((i >> 3) % 2) === g ? 21 : 0]),
    );
  const off = grid((i) => [150, i, 0]);
  await show("dark", off);
  await show(
    "brightness",
    grid((i) => [144 + (i % 8), i, i % 8 === 7 ? 0 : 21]),
  );
  await show("dark-again", off);
  const rgb = [240, 71, 127, 78, 36, 0, 8, 17, 19, 1, 127, 0, 0, 0, 0, 247];
  const custom = await show("custom-red", [rgb]);
  assert.equal(custom.leds[18].color, "#FF0000");
  await show("clear-custom", [
    [128, 17, 0],
    [128, 18, 0],
    [128, 19, 0],
  ]);
  for (let mode = 0; mode < 7; mode++) {
    await show(
      "green-" + mode,
      [4, 18, 30].map((n) => [144 + mode, n, 21]),
    );
  }
  await show(
    "pad-clear",
    [4, 18, 30].map((n) => [150, n, 0]),
  );
  const lamps = [64, 65, 66, 67, 68, 69, 70, 71, 82, 83, 84, 85, 86, 91, 93];
  for (const [name, on] of Object.entries({
    even: [64, 66, 68, 70, 82, 84, 86],
    odd: [65, 67, 69, 71, 83, 85],
    play: [91],
    record: [93],
    none: [],
  })) {
    const v = await show(
      "lamps-" + name,
      lamps.map((n) => [144, n, Number(on.includes(n))]),
    );
    assert.deepEqual(v.lamps, on);
  }
  const tap = (n) => [
    [1, 144, n, 127],
    [1, 128, n, 0],
  ];
  async function preset(name, inputs) {
    const v = await drive({ inputs, inspect: true });
    assert.equal(v.dropped, 0);
    const full = await drive({ redraw: true, inspect: true });
    assert.equal(full.feedback.length, 55);
    frames.push({ name, inputs, page: v.page, messages: full.feedback });
    return full.state;
  }
  await preset("Patchbay", tap(82));
  assert.equal((await preset("Patchbay-layer", tap(35))).routes[3], 1);
  await preset("Steps", tap(83));
  assert.equal(
    (
      await preset("Steps-C4", [
        [1, 144, 25, 127],
        [0, 144, 60, 96],
        [0, 128, 60, 0],
        [1, 128, 25, 0],
      ])
    ).pitch,
    60,
  );
  assert.equal((await preset("Lanes", [[1, 144, 98, 127], ...tap(83), [1, 128, 98, 0]])).pitch, 60);
  await preset("Patterns", tap(84));
  assert.equal((await preset("Patterns-B", tap(65))).slot, 1);
  await preset("Mixer", tap(85));
  assert.equal((await preset("Mixer-50", tap(16))).level, 50);
  await preset("Sends", tap(86));
  assert.equal((await preset("Sends-echo", tap(16))).send, 7);
  const repeat = await preset("Sends-repeat", []);
  assert.equal(repeat.send, 7);
  assert.deepEqual(frames.at(-1).messages, frames.at(-2).messages);
  await show(
    "clear",
    frames.at(-1).messages.map(([s, n]) => [s, n, 0]),
  );
  const file = path.resolve(__dirname, "../fixtures/hardware.json");
  const data =
    JSON.stringify({ model: corner.model, portId: 1, frames }, null, 1).replace(
      /\[\s+([0-9][0-9,\s]+)\s+\]/g,
      (_, v) => "[" + v.replace(/\s/g, "") + "]",
    ) + "\n";
  if (process.argv.includes("--write")) fs.writeFileSync(file, data);
  else assert.equal(fs.readFileSync(file, "utf8"), data);
  console.log(
    "Chromium verified",
    frames.length,
    "frames and",
    frames.reduce((n, f) => n + f.messages.length, 0),
    "messages.",
  );
}
(async () => {
  const browser = await chromium.launch({ args: ["--disable-audio-output", "--mute-audio"] });
  try {
    const page = await browser.newPage({ offline: true });
    await start(page);
    if (!process.argv.includes("--live")) return await replay(page);
    const lines = rl.createInterface({ input: process.stdin, terminal: false });
    for await (const line of lines) {
      const result = await page.evaluate((o) => window.drive(o), JSON.parse(line));
      process.stdout.write(JSON.stringify(result) + "\n");
    }
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
