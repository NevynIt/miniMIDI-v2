// A second pass isolates glare from adjacent lamps and compares RGB to notes.
const { chromium } = require("playwright");
const path = require("node:path");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const trace = require("../fixtures/hardware.json");
const rgb = trace.frames.find((f) => f.name === "custom-red").messages;
const frames = [];
let prior = null;
function put(n) {
  const messages = [];
  if (prior !== null) messages.push([144, prior, 0]);
  if (n !== null) messages.push([n < 40 ? 150 : 144, n, n < 40 ? 5 : 1]);
  frames.push({
    name: n === null ? "dark-" + frames.length : "single-" + n,
    expected: n === null ? [] : [n],
    messages,
  });
  prior = n;
}
const single = [
  ...Array.from({ length: 40 }, (_, i) => i),
  64,
  65,
  66,
  67,
  68,
  69,
  70,
  71,
  82,
  83,
  84,
  85,
  86,
  91,
  93,
];
frames.push({ name: "begin", expected: [], messages: single.map((n) => [144, n, 0]) });
for (const n of single) put(n);
put(null);
for (const [name, messages, expected] of [
  ["note-red", [17, 18, 19].map((n) => [150, n, 5]), [17, 18, 19]],
  ["note-off", [17, 18, 19].map((n) => [128, n, 0]), []],
  ["rgb-red", rgb, [17, 18, 19]],
  ["rgb-repeat", rgb, [17, 18, 19]],
  ["end", single.map((n) => [144, n, 0]), []],
])
  frames.push({ name, messages, expected });

const checkOff = process.argv.includes("--clear");
if (checkOff) {
  const notes = [17, 18, 19];
  frames.length = 0;
  function show(name, messages, on = false) {
    frames.push({ name, messages, expected: on ? notes : [] });
  }
  const send = (name, s, v) =>
    show(
      name,
      notes.map((n) => [s, n, v]),
      !!v,
    );
  send("dark", 150, 0);
  send("red-7", 150, 5);
  send("off-1", 128, 0);
  send("red-7b", 150, 5);
  send("off-7", 134, 0);
  send("zero-7", 150, 0);
  send("red-1", 144, 5);
  send("off-1b", 128, 0);
  send("zero-1", 144, 0);
  show("rgb-only", rgb, true);
  show("rgb-only-repeat", rgb, true);
  send("green", 150, 21);
  show("rgb-from-green", rgb, true);
  send("end", 150, 0);
}
(async () => {
  const browser = await chromium.launch();
  try {
    const page = await browser.newPage({ offline: true });
    await page.addScriptTag({ path: path.resolve(__dirname, "../web/apc-key-25.js") });
    const states = await page.evaluate(
      ({ frames, single }) => {
        const d = document.createElement("apc-key-25");
        document.body.append(d);
        return frames.map((f) => {
          for (const m of f.messages) if (!d.receive(1, m)) throw Error(f.name);
          return single.filter((n) => !!d.led(n));
        });
      },
      { frames, single },
    );
    assert.deepEqual(
      states,
      frames.map((f) => f.expected),
    );
    const file = path.resolve(__dirname, checkOff ? "../fixtures/clear.json" : "../fixtures/walk.json");
    const text =
      '{"model":"APC Key 25 mk2","portId":1,"frames":[\n' +
      frames.map((f) => JSON.stringify(f)).join(",\n") +
      "\n]}\n";
    if (process.argv.includes("--write")) fs.writeFileSync(file, text);
    else assert.equal(fs.readFileSync(file, "utf8"), text);
    console.log("Browser checked", states.length, "steady states.");
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
