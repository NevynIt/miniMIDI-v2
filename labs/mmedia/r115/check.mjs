// MIT · run under the lab's installed Playwright. No device opens.
// Observe Web Audio buffers immediately before scheduling on a muted browser.
import { chromium } from "playwright";
import { unzipSync } from "fflate";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import {
  readFileSync,
  writeFileSync,
  mkdtempSync,
  rmSync,
  mkdirSync,
} from "node:fs";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { execFileSync } from "node:child_process";
import { crc32 } from "node:zlib";
import { events, factory, sampled } from "./take.js";
import { readBank } from "../r98/read.js";

const [engines, delivery] = process.argv.slice(2);
const archive = readFileSync(join(delivery, "R115.zip"));
const root = "miniMIDI/R115-01";
const file = (n) => readFileSync(join(delivery, root, n));
const sha = (b) => createHash("sha256").update(b).digest("hex");
const crc = (b) => crc32(b).toString(16).padStart(8, "0");
const manifest = JSON.parse(file("PACK.JSON"));
const hashes = file("SHA256.TXT").toString();
const entries = unzipSync(archive);
const names = [
  "START.HTM",
  "MMEDIA.HTM",
  "APC.HTM",
  "ALPHA.HTM",
  "LOCAL.TXT",
  "BANK.BIN",
  "LICENSE.TXT",
  "CREDITS.TXT",
  "PACK.JSON",
  "SHA256.TXT",
];
assert.deepEqual(
  Object.keys(entries).sort(),
  names.map((n) => root + "/" + n).sort(),
);
const work = mkdtempSync(join(tmpdir(), "r115-"));
const moved = join(work, "My relocated night #1");
mkdirSync(moved);
for (const n of names) {
  const b = file(n);
  assert(b.equals(entries[root + "/" + n]), n);
  if (n !== "SHA256.TXT") assert(hashes.includes(sha(b) + "  " + n + "\n"), n);
  if (!["PACK.JSON", "SHA256.TXT"].includes(n))
    assert.deepEqual(
      manifest.files.find((f) => f.name === n),
      { name: n, bytes: b.length, sha256: sha(b) },
    );
  writeFileSync(join(moved, n), b);
}
assert(file("BANK.BIN").equals(readFileSync("r98/stage/BANK.BIN")));
const reed = readBank(file("BANK.BIN")).get(8);

function native(messages) {
  const data = execFileSync(resolve(engines, "native"), {
    input: messages.map((row) => row.join(" ")).join("\n") + "\n",
  });
  assert.equal(data.length, 384000);
  return [0, 1].map((ch) => {
    const b = Buffer.alloc(192000);
    for (let i = 0; i < 96000; i++)
      b.writeInt16LE(data.readInt16LE(4 * i + 2 * ch), 2 * i);
    return b;
  });
}
function instrumentation() {
  const q = (window.audit = {
    opened: 0,
    starts: 0,
    stops: 0,
    energy: 0,
    ports: 0,
    notes: [],
    clears: 0,
    access: "deny",
  });
  window.AudioContext = class extends window.AudioContext {
    constructor(opts) {
      super(opts);
      q.opened++;
    }
  };
  // Observe the digital signal *after* the app's gain, even though
  // Chromium cannot send it to a speaker. Never open an input device.
  const link = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function (destination, ...args) {
    if (destination instanceof AudioDestinationNode) {
      const meter = this.context.createAnalyser();
      meter.fftSize = 4096;
      link.call(this, meter);
      const samples = new Float32Array(meter.fftSize);
      window.busLevel = () => {
        meter.getFloatTimeDomainData(samples);
        return Math.max(...samples.map(Math.abs));
      };
      window.master = this;
    }
    return link.call(this, destination, ...args);
  };
  const b = AudioBufferSourceNode.prototype,
    start = b.start,
    stop = b.stop;
  b.start = function (...args) {
    const data = this.buffer;
    if (data) {
      q.starts++;
      q.last = {
        time: performance.now(),
        length: data.length,
        rate: data.sampleRate,
        channels: data.numberOfChannels,
      };
      for (let ch = 0; ch < data.numberOfChannels; ch++) {
        const a = data.getChannelData(ch);
        for (let i = 0; i < a.length; i++) q.energy += a[i] * a[i];
      }
      window.bufferUnderTest = data;
    }
    return start.apply(this, args);
  };
  b.stop = function (...args) {
    q.stops++;
    return stop.apply(this, args);
  };
  const port = {
    id: "keys",
    name: "R115 simulated Keys",
    state: "connected",
    async open() {
      q.portOpens = (q.portOpens || 0) + 1;
    },
    async close() {
      q.closed = true;
    },
    clear() {
      q.clears++;
    },
    send(bytes, at = performance.now()) {
      q.notes.push([at, ...bytes]);
    },
  };
  const access = { outputs: new Map([["keys", port]]) };
  window.unplugFixture = () => {
    port.state = "disconnected";
    access.onstatechange?.();
  };
  Object.defineProperty(navigator, "requestMIDIAccess", {
    value: async (opts) => {
      ++q.ports;
      if (opts.sysex || q.access === "deny") throw Error("Permission denied");
      if (q.access === "wait")
        await new Promise((resolve) => {
          window.allowFixture = resolve;
        });
      return access;
    },
  });
  addEventListener(
    "click",
    (e) => {
      if (e.target.closest("#cardPlay,#reedPlay,#play,.pad"))
        q.click = performance.now();
    },
    true,
  );
}

const browser = await chromium.launch({
  args: [
    "--mute-audio",
    "--disable-audio-input",
    "--disable-audio-output",
    "--no-proxy-server",
  ],
});
const report = {
  archiveSha256: sha(archive),
  archiveBytes: archive.length,
  unpackedBytes: names.reduce((sum, n) => sum + file(n).length, 0),
  chromium: browser.version(),
  coldMs: {},
  renders: [],
};
const issues = [],
  seen = [];
let server;
async function fresh(path, { local = false, noStorage = false } = {}) {
  const p = await browser.newPage({
    offline: !local,
    viewport: { width: 1366, height: 900 },
  });
  p.setDefaultTimeout(5800);
  p.on("pageerror", (err) => issues.push(err.message.slice(0, 180)));
  p.on("request", (r) => {
    const u = new URL(r.url());
    if (u.protocol === "file:") seen.push(u.pathname);
    else if (
      !["data:", "blob:", "about:"].includes(u.protocol) &&
      !(local && u.hostname === "127.0.0.1")
    )
      issues.push("external request " + u.protocol);
  });
  await p.addInitScript(instrumentation);
  if (noStorage)
    await p.addInitScript(() =>
      Object.defineProperty(window, "localStorage", {
        get() {
          throw Error("denied");
        },
      }),
    );
  await p.goto(
    local
      ? path
      : pathToFileURL(join(moved, path.split("#")[0])).href +
          (path.includes("#") ? "#" + path.split("#")[1] : ""),
  );
  return p;
}
async function ready(p, name) {
  await p.waitForFunction(
    (n) =>
      n === "APC.HTM"
        ? document.querySelector("#status")?.textContent.startsWith("Virtual")
        : n === "ALPHA.HTM"
          ? document.querySelector("#position")?.textContent === "Stopped"
          : n === "MMEDIA.HTM"
            ? document.querySelectorAll(".tile").length === 75
            : document.querySelector("#cardPlay")?.onclick != null,
    name,
  );
  report.coldMs[name] = Math.round(await p.evaluate(() => performance.now()));
  assert((await p.locator("body").innerText()).includes(manifest.edition));
  assert.equal(await p.locator("link[rel=stylesheet],script[src]").count(), 0);
  assert.equal(await p.locator("header .brand").count(), 1);
  assert.equal(
    await p.locator("header .brand").getAttribute("href"),
    "./START.HTM",
  );
  assert.equal(await p.locator("#sound").getAttribute("aria-pressed"), "false");
  assert.equal(
    await p.evaluate(() => audit.opened + audit.ports + audit.starts),
    0,
  );
  for (const width of [320, 390, 1366]) {
    await p.setViewportSize({ width, height: 900 });
    const layout = await p.evaluate(() => [
      document.documentElement.scrollWidth,
      getComputedStyle(document.querySelector("header")).display,
      document.querySelector("header #sound").getBoundingClientRect().right,
    ]);
    assert(
      layout[0] <= width + 1 && layout[1] === "flex" && layout[2] <= width + 1,
      JSON.stringify(layout),
    );
  }
}
async function home(p) {
  await p.locator("header .brand").press("Enter");
  await p.waitForURL(/START.HTM$/);
  await p.waitForSelector("#cardPlay");
  assert.equal(await p.evaluate(() => audit.ports + audit.starts), 0);
  await p.close();
}
async function snapshot(p) {
  const bytes = await p.evaluate(() => {
    const b = window.bufferUnderTest;
    return Array.from({ length: b.numberOfChannels }, (_, ch) => {
      const pcm = Int16Array.from(b.getChannelData(ch), (v) => v * 65536);
      const data = new Uint8Array(pcm.buffer);
      let text = "";
      for (let i = 0; i < data.length; i += 8192)
        text += String.fromCharCode(...data.subarray(i, i + 8192));
      return btoa(text);
    });
  });
  return bytes.map((data) => Buffer.from(data, "base64"));
}
async function playTake(p, state, model) {
  const n = await p.evaluate(() => audit.starts);
  await p.click("#cardPlay");
  await p.waitForFunction((n) => audit.starts > n, n);
  const a = await p.evaluate(() => audit);
  assert.equal(a.last.rate, 48000);
  assert.equal(a.last.length, 96000);
  assert.equal(a.last.channels, model ? 2 : 1);
  await p.waitForFunction(() => window.busLevel?.() > 0.0001);
  const actual = await snapshot(p);
  const expected = model
    ? native(events(state))
    : [Buffer.from(sampled(reed, state)[0].buffer)];
  actual.forEach((b, i) =>
    assert(b.equals(expected[i]), "PCM differs on channel " + i),
  );
  if (state === factory)
    assert.deepEqual(
      actual.map(crc),
      model ? manifest.take.alphaModelPcm16 : manifest.take.browserPcm16,
    );
  const pcm = new Int16Array(actual[0].buffer, actual[0].byteOffset, 96000);
  report.renders.push({
    engine: model ? "Alpha simulation" : "Browser",
    ...state,
    crc32: actual.map(crc),
    first: pcm.findIndex((v) => v !== 0),
    last: pcm.findLastIndex((v) => v !== 0),
  });
  assert.equal(await p.locator("#cardCursor").isVisible(), true);
  return pcm;
}
const sample = '[data-engine="sample"]',
  model = '[data-engine="model"]',
  usb = '[data-engine="usb"]';
async function studio() {
  const p = await fresh("START.HTM");
  await ready(p, "START.HTM");
  await p.click("#cardPlay");
  assert.equal(await p.evaluate(() => audit.opened), 0);
  await p.click("#sound");
  const dry = await playTake(p, factory, false);
  report.gestureToBufferMs = Math.round(
    await p.evaluate(() => audit.last.time - audit.click),
  );
  await p.click(model);
  assert.equal(await p.evaluate(() => audit.stops), 1);
  await playTake(p, factory, true);
  await p.click(sample);
  await p.locator("#cardAttack").press("End");
  const slow = { attack: 127, release: 38 };
  const softer = await playTake(p, slow, false);
  const energy = (pcm) => pcm.slice(0, 480).reduce((sum, v) => sum + v * v, 0);
  assert(energy(softer) < energy(dry) / 10);
  await p.locator("#cardRelease").press("Home");
  const edit = { attack: 127, release: 0 };
  const short = await playTake(p, edit, false);
  assert(short.findLastIndex(Boolean) < softer.findLastIndex(Boolean));
  await p.click("#cardStop");
  await p.click(model);
  await playTake(p, edit, true);
  const before = await p.evaluate(() => audit.stops);
  await p.click("#sound");
  assert.equal(await p.evaluate(() => audit.stops), before + 1);
  assert.equal(await p.locator("#cardCursor").isVisible(), false);
  assert.equal(await p.evaluate(() => master.gain.value), 0);
  await p.waitForTimeout(160);
  assert.equal(await p.evaluate(() => busLevel()), 0);
  report.postMutePeak = 0;
  const download = p.waitForEvent("download");
  await p.click("#cardSave");
  const saved = readFileSync(await (await download).path());
  assert.deepEqual(JSON.parse(saved), { format: "NIGHT8-REED-1", ...edit });
  await p.click("#cardReset");
  assert.equal(await p.inputValue("#cardAttack"), "5");
  for (const invalid of [
    Buffer.from('{"format":"NIGHT8-REED-1","attack":128,"release":1}'),
    Buffer.alloc(257),
  ]) {
    await p.setInputFiles("#cardFile", {
      name: "bad.json",
      mimeType: "application/json",
      buffer: invalid,
    });
    await p.waitForFunction(() => cardStatus.textContent.includes("rejected"));
    assert.equal(await p.inputValue("#cardAttack"), "5");
  }
  await p.click(usb);
  await p.click("#cardPorts");
  await p.waitForFunction(() => cardStatus.textContent.includes("permission"));
  await p.evaluate(() => (audit.access = "wait"));
  await p.click("#cardPorts");
  await p.click(sample);
  await p.evaluate(() => allowFixture());
  assert.equal(await p.locator("#cardPort option").count(), 0);
  assert.equal(await p.evaluate(() => audit.notes.length), 0);
  // A grant on file: still needs explicit output selection. Switching
  // away must prevent the later beats even with a valid permission.
  await p.click(usb);
  await p.evaluate(() => (audit.access = "allow"));
  await p.click("#cardPorts");
  await p.selectOption("#cardPort", "keys");
  await p.click("#sound");
  const starts = await p.evaluate(() => audit.starts);
  await p.click("#cardPlay");
  await p.waitForFunction(() => audit.notes.length >= 8);
  await p.click(sample);
  await p.waitForTimeout(560);
  assert.equal(await p.evaluate(() => audit.starts), starts);
  assert.equal(
    await p.evaluate(
      () => audit.notes.filter(([, status]) => status === 0x92).length,
    ),
    3,
  );
  assert.equal(await p.evaluate(() => audit.closed), true);
  await p.click("#cardGuide summary");
  assert(await p.locator("#cardGuide a").isVisible());
  await home(p);
  return saved;
}
async function loopback(saved) {
  // Serve only the already verified demo launcher to test the permission fallback.
  server = createServer((req, res) => {
    if (req.url !== "/START.HTM") return res.writeHead(404).end();
    res
      .writeHead(200, { "content-type": "text/html; charset=utf-8" })
      .end(file("START.HTM"));
  });
  await new Promise((ok) => server.listen(0, "127.0.0.1", ok));
  const p = await fresh(
    "http://127.0.0.1:" + server.address().port + "/START.HTM",
    { local: true, noStorage: true },
  );
  await p.setInputFiles("#cardFile", {
    name: "Reed.json",
    mimeType: "application/json",
    buffer: saved,
  });
  await p.waitForFunction(() => cardStatus.textContent.includes("loaded"));
  assert.equal(await p.inputValue("#cardAttack"), "127");
  assert.equal(await p.inputValue("#cardRelease"), "0");
  await p.click("#sound");
  await p.click(usb);
  await p.evaluate(() => (audit.access = "allow"));
  await p.click("#cardPorts");
  await p.click("#cardPlay");
  assert.equal(await p.evaluate(() => audit.notes.length), 0);
  await p.selectOption("#cardPort", "keys");
  await p.click("#cardPlay");
  await p.waitForFunction(() => audit.notes.length === 14);
  await p.waitForFunction(() => cardStatus.textContent === "Stopped");
  const a = await p.evaluate(() => audit);
  assert.equal(a.starts + a.opened, 0);
  const planned = events({ attack: 127, release: 0 });
  assert.deepEqual(
    a.notes.map((r) => r.slice(1)),
    planned.map((r) => r.slice(1)),
  );
  const sent = a.notes.map(([t, ...rest], i) => [planned[i][0], ...rest]);
  const jitter = a.notes.map(([t], i) =>
    Math.abs(t - a.notes[0][0] - planned[i][0]),
  );
  report.midi = {
    messages: sent.length,
    requestedTimeErrorMs: Math.round(Math.max(...jitter) * 10) / 10,
    nativePcm16: native(sent).map(crc),
  };
  assert.deepEqual(report.midi.nativePcm16, report.renders.at(-1).crc32);
  await p.click("#cardPlay");
  await p.click("#cardStop");
  const afterStop = await p.evaluate(() => audit);
  assert(afterStop.clears >= 1);
  assert.deepEqual(
    afterStop.notes.slice(-3).map((row) => row.slice(1)),
    [62, 65, 69].map((n) => [130, n, 0]),
  );
  await p.waitForTimeout(540);
  assert.equal(
    await p.evaluate(() => audit.notes.length),
    afterStop.notes.length,
  );
  await p.click("#cardPlay");
  await p.evaluate(() => unplugFixture());
  assert.match(await p.innerText("#cardStatus"), /disconnected/);
  assert(await p.isEnabled("#cardPlay"));
  assert.equal(await p.evaluate(() => audit.starts), 0);
  await p.click(sample);
  await p.click("#cardPlay");
  await p.waitForFunction(() => audit.energy > 0);
  await p.click("#cardStop");
  await p.close();
}
async function editor() {
  const p = await fresh("MMEDIA.HTM");
  await ready(p, "MMEDIA.HTM");
  const count = await p.evaluate(async () => {
    const seen = new Set();
    for (const node of document.querySelectorAll(".tile")) {
      const sheet = node.dataset.sheet;
      if (seen.has(sheet)) continue;
      const src = getComputedStyle(node).backgroundImage;
      if (!src.startsWith('url("data:image/png;'))
        throw Error("Missing inline artwork");
      const image = new Image();
      image.src = src.slice(5, -2);
      await image.decode();
      seen.add(sheet);
    }
    return seen.size;
  });
  assert.equal(count, 3);
  await p.click("#sound");
  await p.click("#toggle");
  await p.click("#abPlay");
  await p.waitForFunction(() => abStatus.textContent.startsWith("Hearing"));
  await p.locator(".abSide").last().click();
  await p.waitForFunction(() => abStatus.textContent.includes("Copper"));
  await p.click("#abStop");
  await p.click("#toggle");
  await p.click("#nightPlay");
  await p.waitForFunction(() => audit.energy > 0);
  await p.click("#nightPlay");
  await p.click("#reedLink");
  await p.waitForFunction(() => reedChecksum.textContent.includes("38df0953"));
  await p
    .frameLocator("#reedFrame")
    .getByRole("slider", { name: "Drive" })
    .press("ArrowRight");
  await p.waitForFunction(() => reedChecksum.textContent.includes("42465b4e"));
  await p.click("#reedPlay");
  await p.waitForFunction(() => audit.last.length === 184320);
  assert.deepEqual((await snapshot(p)).map(crc), ["42465b4e", "42465b4e"]);
  await p.click("#reedPlay");
  await p.click("#reedBack");
  await p.click("#bankLink");
  await p.locator("#bankPads button").first().click();
  await p.waitForFunction(() => audit.last.length === 4224);
  await p.click("#bankPlay");
  await p.waitForFunction(() => audit.last.length === 192000);
  assert.deepEqual((await snapshot(p)).map(crc), ["6117bb04"]);
  await p.click("#bankFlash");
  await p.click("#bankPlay");
  await p.waitForFunction(
    () => audit.last.length === 192000 && audit.starts >= 5,
  );
  assert.deepEqual((await snapshot(p)).map(crc), ["284622f2"]);
  await p.click("#reedBack");
  await p.click("#studioLink");
  await p.click(model);
  await p.click("#cardPlay");
  await p.waitForFunction(() => audit.last.length === 96000);
  assert.deepEqual((await snapshot(p)).map(crc), manifest.take.alphaModelPcm16);
  await p.click("#sound");
  assert.equal(await p.evaluate(() => audit.ports), 0);
  await home(p);
}
async function live() {
  const p = await fresh("APC.HTM#pads");
  await ready(p, "APC.HTM");
  await p.click("#guide");
  await p.click("#close");
  await p.click("#sound");
  const strengths = [32, 64, 96, 127];
  for (const [i, n] of [16, 17, 24, 25].entries()) {
    const pad = p.locator('.pad[data-note="' + n + '"]');
    const before = await p.evaluate(() => audit.energy);
    await pad.click();
    assert((await p.innerText("#result")).endsWith("velocity " + strengths[i]));
    await p.waitForFunction((v) => audit.energy > v, before);
    assert.deepEqual(
      await p.evaluate(() => [audit.last.channels, audit.last.rate]),
      [2, 48000],
    );
  }
  report.kickVelocities = strengths;
  await p.click("#play");
  await p.waitForFunction(() => window.busLevel?.() > 0.0001);
  await p.waitForTimeout(260);
  await p.click("#stop");
  await p.click("#sound");
  const cuts = await p.evaluate(() => audit.stops);
  assert(cuts > 0);
  const a = await p.evaluate(() => audit.starts);
  await p.waitForTimeout(160);
  assert.equal(await p.evaluate(() => audit.starts), a);
  assert.equal(await p.evaluate(() => audit.ports), 0);
  await home(p);
}

async function rehearsal() {
  const p = await fresh("ALPHA.HTM");
  await ready(p, "ALPHA.HTM");
  await p.click("#sound");
  await p.click("#show");
  await p.waitForFunction(() => audit.energy > 0);
  await p.waitForFunction(
    () => document.querySelector("#position").innerText === "Bar 2 of 8",
  );
  assert.equal(await p.locator("apc-key-25 .key[data-score]").count(), 3);
  assert.equal(await p.locator("apc-key-25 .sustain[data-score]").count(), 1);
  for (const n of [5, 7]) {
    await p.waitForFunction(
      (n) =>
        document.querySelector("#position").innerText === "Bar " + n + " of 8",
      n,
      { timeout: 13000 },
    );
    assert.match(await p.innerText("#stage"), n === 5 ? /space/ : /beat/);
  }
  await p.waitForFunction(
    () => document.querySelector("#position").innerText === "Stopped",
    null,
    { timeout: 9000 },
  );
  report.flashHits = parseInt(await p.innerText("#hits"));
  assert.equal(report.flashHits, 109);
  await p.selectOption("#bank", "0");
  assert.equal(await p.innerText("#hits"), "Synth only");
  const a = await p.evaluate(() => audit.energy);
  await p.click("#show");
  await p.waitForFunction((n) => audit.energy > n, a);
  await p.click("#panic");
  await p.waitForFunction(
    () => document.querySelector("#position").innerText === "Panic",
  );
  assert(await p.locator("#show").isDisabled());
  await p.click("#play");
  await p.waitForFunction(() =>
    document.querySelector("#position").innerText.startsWith("Step"),
  );
  await p.click("#stop");
  await p.click("#sound");
  assert.equal(await p.evaluate(() => audit.ports), 0);
  await home(p);
}

try {
  const patch = await studio();
  console.log(
    "PASS direct file, edited chord, simulated Alpha and denied access",
  );
  await loopback(patch);
  console.log(
    "PASS local import, MIDI bytes, native replay, stop and cable loss",
  );
  await editor();
  console.log(
    "PASS atlas, SpessaSynth, NIGHT 8, mMedia Reed edit, pads, both banks",
  );
  await live();
  console.log("PASS APC Live feedback and stereo");
  await rehearsal();
  console.log("PASS R101 eight bars, synth fallback and latched Panic");
  assert.deepEqual(issues, []);
  for (const pathname of seen)
    assert(/\/(START|MMEDIA|APC|ALPHA)\.HTM$/.test(pathname), pathname);
  console.log(JSON.stringify(report, null, 2));
  writeFileSync(
    join(delivery, "checks.json"),
    JSON.stringify(report, null, 2) + "\n",
  );
} finally {
  server?.close();
  await browser.close();
  rmSync(work, { force: true, recursive: true });
}
