// Exercise real Web Audio nodes in a muted Chromium with no device inputs or outputs.
const assert = require("node:assert/strict");
const { chromium } = require("playwright");
const { pathToFileURL } = require("node:url");
const { resolve } = require("node:path");
const { execFileSync } = require("node:child_process");
const root = process.env.APC_LIVE_URL || "http://127.0.0.1:8103/";
const file = (name) => pathToFileURL(resolve(name)).href;
const pages = [
  ["index.html", "monitor"],
  ["pair.html", "pair"],
  ["surfaces.html", "stock"],
  ["map.html", "map"],
  ["set.html", "set"],
  ["r85.html", "trial"],
  ["r94/", "reed"],
  ["surfaces.html#files", "files"],
  ["map.html#files", "files"],
  ["set.html#files", "files"],
];
const local = [
  ["example.html", "pair"],
  ["build/APC-Key-25.html", "monitor"],
  ["build/APC-Surfaces.html", "stock"],
  ["build/APC-Files.html", "files"],
  ["build/APC-Chooser.html", "map"],
  ["build/APC-Night-8.html", "set"],
  ...["grid", "keys"]
    .filter((n) => require("node:fs").existsSync("build/APC-" + n + ".html"))
    .map((n) => ["build/APC-" + n + ".html", "files"]),
];
function observe() {
  const stats = (window.stats = { contexts: 0, peak: 0, started: 0, notes: [], inputs: 0, disconnected: 0 });
  const deny = () => {
    stats.inputs++;
    throw Error("Unexpected device access");
  };
  Object.defineProperty(navigator, "requestMIDIAccess", { value: deny });
  if (navigator.mediaDevices) Object.defineProperty(navigator.mediaDevices, "getUserMedia", { value: deny });
  const Audio = window.AudioContext;
  window.AudioContext = window.webkitAudioContext = class extends Audio {
    constructor(opts) {
      super(opts);
      stats.contexts++;
      window.ctx = this;
    }
  };
  const connect = AudioNode.prototype.connect,
    disconnect = AudioNode.prototype.disconnect;
  AudioNode.prototype.connect = function (node, ...args) {
    if (node === this.context.destination) {
      window.master = this;
      const analyser = this.context.createAnalyser();
      const samples = new Float32Array(analyser.fftSize);
      connect.call(this, analyser);
      const timer = setInterval(() => {
        if (analyser.context.state === "closed") {
          clearInterval(timer);
          return;
        }
        analyser.getFloatTimeDomainData(samples);
        for (const x of samples) stats.peak = Math.max(stats.peak, Math.abs(x));
      }, 8);
    }
    return connect.call(this, node, ...args);
  };
  AudioNode.prototype.disconnect = function (...args) {
    if (this === window.master) stats.disconnected++;
    return disconnect.apply(this, args);
  };
  for (const Node of [AudioBufferSourceNode, OscillatorNode]) {
    const start = Node.prototype.start;
    Node.prototype.start = function (...args) {
      stats.started++;
      if (this.frequency) stats.notes.push(this.frequency.value);
      if (this.buffer?.length === 55680) {
        const samples = new Int16Array(2 * this.buffer.length);
        for (let i = 0; i < 2; ++i)
          this.buffer.getChannelData(i).forEach((v, j) => (samples[j * 2 + i] = v * 32768));
        let x = -1;
        for (const byte of new Uint8Array(samples.buffer)) {
          x ^= byte;
          for (let i = 0; i < 8; i++) x = x & 1 ? (x >>> 1) ^ 0xedb88320 : x >>> 1;
        }
        stats.joined = (~x >>> 0).toString(16);
      }
      return start.apply(this, args);
    };
  }
}
async function nav(page, url, home) {
  await page.route(home, (r) =>
    r.fulfill({ contentType: "text/html", body: "<title>Experiment menu</title>" }),
  );
  for (const how of ["symbol", "Enter"]) {
    if (how === "Enter") await page.goto(url);
    const brand = page.getByRole("link", { name: "miniMIDI Labs", exact: true });
    assert.equal(await brand.count(), 1);
    assert.ok(await brand.isVisible());
    assert.match(await brand.textContent(), /miniMIDI/);
    assert.equal(await brand.evaluate((a) => a.href), home);
    assert.equal(await brand.evaluate((a) => a.closest("header").querySelector("a") === a), true);
    if (how === "symbol") await brand.locator("svg").click();
    else await brand.press("Enter");
    await page.waitForURL(home);
    assert.equal(await page.title(), "Experiment menu");
  }
}
async function check(browser, url, kind) {
  const page = await browser.newPage({ viewport: { width: 1366, height: 950 } });
  page.setDefaultTimeout(4500);
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  page.on("response", (r) => {
    if (r.status() >= 400) errors.push(r.url());
  });
  await page.addInitScript(observe);
  const button = page.locator("header #sound");
  const ready = async (enabled = false) => {
    await page.waitForSelector("header #sound:enabled");
    assert.equal(await page.locator("#sound").count(), 1);
    assert.equal(await button.innerText(), enabled ? "Mute sound" : "Enable sound");
    assert.equal(await button.getAttribute("aria-pressed"), String(enabled));
    assert.equal(await page.evaluate(() => stats.contexts), 0);
  };
  const click = (sel) => page.locator(sel).click();
  const enable = async () => {
    await button.press("Enter");
    await page.waitForFunction(() => window.ctx?.state === "running" && window.master?.gain.value > 0);
    assert.equal(await button.innerText(), "Mute sound");
    assert.equal(await button.getAttribute("aria-pressed"), "true");
  };
  const mute = async () => {
    const check = await button.evaluate((b) => {
      const before = stats.disconnected;
      b.click();
      return [b.textContent, b.getAttribute("aria-pressed"), master.gain.value, stats.disconnected - before];
    });
    assert.deepEqual(check, ["Enable sound", "false", 0, 1], "same-turn mute");
    await page.waitForFunction(() => ctx.state === "closed");
    const count = await page.evaluate(() => stats.started);
    await page.waitForTimeout(70);
    assert.equal(await page.evaluate(() => stats.started), count);
  };
  const hold = async (id = "apc-key-25") => {
    await page.locator(id).first().focus();
    await page.keyboard.down("q");
  };
  const play = async () => {
    if (kind === "stock") await click("#play");
    else if (kind === "map" || kind === "set") await click(".pad[data-note='25']");
    else if (kind === "trial") await click("#hold");
    else if (kind === "reed") await click("#run");
    else await hold();
  };
  try {
    await page.goto(url);
    await ready();
    if (kind === "set") {
      await click("#try");
      await page.waitForTimeout(90);
      await click("#try");
    }
    if (["stock", "map", "set"].includes(kind)) {
      await click("#play");
      await page.waitForTimeout(120);
      await click(kind === "stock" ? "#play" : "#stop");
    } else if (kind === "reed") {
      await click("#next");
      await click("#reset");
    } else {
      await hold();
      await page.keyboard.up("q");
    }
    await ready();
    await enable();
    if (!url.startsWith("file:")) {
      assert.equal(await page.evaluate(() => localStorage.getItem("minimidi.sound")), "on");
      await page.reload();
      await ready(true); // The first play after navigation must produce the whole event.
    }
    await play();
    await page.waitForFunction(() => stats.peak > 0.0001);
    const data = await page.evaluate(() => stats);
    if (kind === "reed") assert.equal(data.joined, "bb826055");
    if (["monitor", "pair", "trial"].includes(kind)) {
      const expected = kind === "trial" ? 493.8833 : 261.6256;
      assert.ok(Math.abs(data.notes[0] - expected) < 0.01, JSON.stringify(data));
    }
    if (kind === "trial") {
      await click("#chord");
      await click("#next");
      await click("#next");
      assert.deepEqual(await page.evaluate(() => stats.notes), data.notes, "file commands leaked into audio");
    }
    await mute();
    await page.keyboard.up("q");
    await enable();
    if (kind === "pair" || kind === "monitor") {
      if (kind === "pair") await hold("#b");
      else await click(".pad[data-note='32']");
      await page.waitForFunction(() => stats.notes.length === 2);
    }
    if (kind === "trial") {
      await click("#reset");
      await click(".pad[data-note='25']");
      await page.waitForFunction(() => stats.notes.length === 2);
    }
    if (kind === "reed") {
      await click("#reset");
      await page.evaluate(() => { stats.peak = 0; });
      await click("#browser .hold");
      await page.waitForFunction(() => stats.peak > .0001);
      await page.waitForFunction(() => document.querySelector("#voices").textContent.includes("1 sounding"));
      await click("#reset");
      for (let j = 0; j < 14; j++) await click("#next");
      assert.equal(await page.locator("#steps").innerText(), "14 / 14");
      assert.equal(await page.locator("#voices").innerText(), "0 gated · 0 sounding");
    }
    await button.press("Space");
    await page.waitForFunction(() => ctx.state === "closed");
    assert.equal(await button.innerText(), "Enable sound");
    assert.equal(await page.evaluate(() => stats.inputs), 0);
    if (!url.startsWith("file:")) {
      assert.equal(await page.evaluate(() => localStorage.getItem("minimidi.sound")), "off");
      await page.reload();
      await ready();
    }
    {
      for (const width of [320, 390, 768, 1280]) {
        await page.setViewportSize({ width, height: 900 });
        assert.ok(
          await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1),
          "overflow at " + width,
        );
        assert.ok(await button.isVisible(), "sound hidden at " + width);
      }
      const home = url.startsWith("file:")
        ? "https://ai.dweomyr.it/minimidi"
        : new URL("/minimidi", url).href;
      await nav(page, url, home);
    }
    assert.deepEqual(errors, []);
    console.log("OK", url, "peak", data.peak.toFixed(5));
  } catch (e) {
    console.error(
      url,
      errors,
      await page
        .locator("body")
        .innerText()
        .then((s) => s.slice(0, 320)),
    );
    throw e;
  } finally {
    await page.close();
  }
}
// Render just the APC HTML with the repository gallery's own two transforms.
async function gallery(browser) {
  const html = JSON.parse(
    execFileSync(
      "python3",
      [
        "-B",
        "-c",
        `
from pathlib import Path
import tempfile, json, os, sys
os.chdir("../..")
sys.path.insert(0,"docs/showcase")
from navigation import link_home
from extras import controllers
src=Path("labs/apc-emulator/web")
with tempfile.TemporaryDirectory() as folder:
    root=Path(folder)
    (root/"apc-emulator").mkdir()
    controllers(root)
    pages={p.relative_to(src):p.read_text() for p in src.rglob("*.html")}
    pages[Path("pair.html")]=(root/"apc-emulator/pair.html").read_text()
    print(json.dumps({str(p):link_home(Path("apc-emulator")/p,text) for p,text in pages.items()}))
`,
      ],
      { encoding: "utf8" },
    ),
  );
  const home = "https://gallery.invalid/miniMIDI-v2/",
    base = home + "apc-emulator/";
  for (const path of Object.keys(html)) {
    const page = await browser.newPage();
    page.setDefaultTimeout(4500);
    const errors = [];
    page.on("pageerror", (err) => errors.push(err.message));
    await page.route("**/*", (route) => {
      const url = route.request().url();
      if (!url.startsWith(base)) return route.abort();
      const name = url.slice(base.length);
      return html[name]
        ? route.fulfill({ contentType: "text/html", body: html[name] })
        : route.fulfill({ path: resolve("web", name) });
    });
    try {
      await page.goto(base + path);
      await page.waitForSelector("#sound:enabled");
      await nav(page, base + path, home);
      assert.deepEqual(errors, []);
    } finally {
      await page.close();
    }
  }
  console.log("OK gallery symbol + Enter on", Object.keys(html).length, "pages");
}
async function preferences(browser) {
  const session = await browser.newContext();
  session.setDefaultTimeout(4500);
  await session.addInitScript(observe);
  const monitor = await session.newPage(),
    reed = await session.newPage();
  const key = "minimidi.sound";
  const expectSound = async (p, on) => {
    const b = await p.waitForSelector('#sound:enabled[aria-pressed="' + on + '"]');
    assert.equal(await b.innerText(), on ? "Mute sound" : "Enable sound");
  };
  try {
    await monitor.goto(root);
    await monitor.evaluate((k) => localStorage.setItem(k, "ON"), key);
    await reed.goto(root + "r94/");
    await expectSound(reed, false);
    assert.equal(await reed.evaluate((k) => localStorage.getItem(k), key), "ON", "no implicit save");
    await reed.click("#sound");
    await expectSound(monitor, true);
    assert.equal(await monitor.evaluate(() => stats.contexts), 0);
    await monitor.locator("apc-key-25").focus();
    await monitor.keyboard.down("q");
    await monitor.waitForFunction(() => stats.peak > 0.0001);
    await reed.click("#sound");
    await expectSound(monitor, false);
    assert.deepEqual(await monitor.evaluate(() => [master.gain.value, stats.disconnected]), [0, 1]);
    await monitor.keyboard.up("q");
    await monitor.keyboard.press("e");
    assert.equal(await monitor.evaluate(() => stats.started), 1, "remote mute holds");

    await monitor.click("#sound");
    await expectSound(reed, true);
    assert.equal(await reed.evaluate(() => stats.contexts), 1, "remote enable waits for interaction");
    await reed.click("#run");
    await reed.waitForFunction(() => stats.joined === "bb826055" && stats.peak > 0.0001);
    await monitor.click("#sound");
    await expectSound(reed, false);
    assert.deepEqual(await reed.evaluate(() => [master.gain.value, stats.disconnected]), [0, 2]);

    // Same-tab changes while away do not trigger a storage event here.
    await monitor.evaluate((k) => {
      localStorage.setItem(k, "on");
      window.dispatchEvent(new PageTransitionEvent("pageshow", { persisted: true }));
    }, key);
    await expectSound(monitor, true);
    assert.equal(await monitor.evaluate(() => stats.contexts), 2);
    await monitor.click("#sound"); // Mute an armed page without opening audio.
    assert.equal(await monitor.evaluate((k) => localStorage.getItem(k), key), "off");
    assert.equal(await monitor.evaluate(() => stats.contexts), 2);
    await reed.evaluate((k) => localStorage.setItem(k, "on"), key);
    await expectSound(monitor, true);
    await reed.evaluate(() => localStorage.clear());
    await expectSound(monitor, false);
    console.log("OK shared preference in both directions, held note, queued replay, pageshow and clear");
  } finally {
    await session.close();
  }
}
async function blockedStorage(browser) {
  for (const writesOnly of [false, true]) {
    const p = await browser.newPage();
    p.setDefaultTimeout(4500);
    await p.addInitScript(observe);
    await p.addInitScript((writesOnly) => {
      const deny = () => {
        throw new DOMException("Blocked", "SecurityError");
      };
      if (writesOnly) Storage.prototype.setItem = deny;
      else Object.defineProperty(window, "localStorage", { get: deny });
    }, writesOnly);
    const errors = [];
    p.on("pageerror", (e) => errors.push(e.message));
    await p.goto(root);
    await p.click("#sound:enabled[aria-pressed=false]");
    await p.evaluate(() => window.dispatchEvent(new Event("pageshow")));
    await p.locator("apc-key-25").focus();
    await p.keyboard.press("q");
    await p.waitForFunction(() => stats.peak > 0.0001);
    await p.click("#sound[aria-pressed=true]");
    assert.equal(await p.evaluate(() => master.gain.value), 0);
    assert.deepEqual(errors, []);
    await p.close();
  }
  console.log("OK storage blocked or read-only");
}
async function race(browser) {
  const p = await browser.newPage();
  await p.addInitScript(observe);
  await p.goto(root);
  await p.waitForSelector("#sound:enabled");
  const result = await p.evaluate(async () => {
    const button = document.querySelector("#sound");
    let ready;
    const resume = AudioContext.prototype.resume;
    AudioContext.prototype.resume = () =>
      new Promise((resolve) => {
        ready = resolve;
      });
    button.click();
    button.click();
    ready();
    await Promise.resolve();
    const cancelled = [button.textContent, master.gain.value];
    AudioContext.prototype.resume = () => Promise.reject(Error("denied"));
    button.click();
    await Promise.resolve();
    const denied = [button.textContent, master.gain.value, document.querySelector(".sound-error").hidden];
    AudioContext.prototype.resume = resume;
    return { cancelled, denied };
  });
  assert.deepEqual(result, { cancelled: ["Enable sound", 0], denied: ["Enable sound", 0, false] });
  await p.click("#sound");
  await p.waitForFunction(() => master.gain.value > 0);
  await p.evaluate(() => window.dispatchEvent(new Event("pagehide")));
  assert.deepEqual(await p.evaluate(() => [master.gain.value, localStorage.getItem("minimidi.sound")]), [
    0,
    "on",
  ]);
  assert.equal(await p.locator("#sound").innerText(), "Mute sound");
  await p.close();
  console.log("OK cancel pending resume, retry denied audio, pagehide");
}
(async () => {
  const browser = await chromium.launch({
    args: ["--mute-audio", "--disable-audio-output", "--disable-audio-input"],
  });
  try {
    await preferences(browser);
    await blockedStorage(browser);
    for (const [path, kind] of pages) await check(browser, root + path, kind);
    for (const [path, kind] of local) await check(browser, file(path), kind);
    await race(browser);
    await gallery(browser);
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
