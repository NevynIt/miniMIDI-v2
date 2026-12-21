"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const { chromium } = require("playwright");
const root = process.env.APC_LIVE_URL || "http://127.0.0.1:8103/";
const url = root + "r94/";
const stop = () => {
  try {
    fs.lstatSync("/tmp/minimidi-watch-20261219/STOP");
    throw Error("STOP");
  } catch (e) {
    if (e.code !== "ENOENT") throw e;
  }
};
(async () => {
  stop();
  const b = await chromium.launch({ args: ["--mute-audio"] });
  try {
    const p = await b.newPage({ viewport: { width: 1380, height: 940 }, hasTouch: true });
    p.setDefaultTimeout(4000);
    const errors = [];
    p.on("pageerror", (e) => errors.push(e.message));
    p.on("console", (m) => {
      if (m.type() === "error") errors.push(m.text());
    });
    p.on("request", (r) => {
      if (!r.url().startsWith(root) && !r.url().startsWith("data:")) errors.push(r.url());
    });
    await p.addInitScript(() => {
      const reject = () => {
        throw new Error("Hardware or audio access");
      };
      window.AudioContext = window.webkitAudioContext = reject;
      navigator.requestMIDIAccess = reject;
      if (navigator.mediaDevices) navigator.mediaDevices.getUserMedia = reject;
    });
    const click = (s) => p.locator(s).click();
    const text = (s) => p.locator(s).innerText();
    const eq = async (s, t) => assert.equal(await text(s), t, s);
    const readout = async (values) => {
      for (const [i, n] of ["drive", "tone", "level"].entries()) await eq("#" + n, String(values[i]));
    };
    const page = async (id, value) => eq("#" + id + " .local b", value);
    const pad = (n) => '.pad[data-note="' + n + '"]';
    const lamp = (n) => p.evaluate((n) => document.querySelector("apc-key-25").led(n), n);
    const ready = () => p.waitForSelector("body[data-ready]");
    await p.goto(root);
    await click('a[href="./r94/"]');
    await ready();
    assert.equal(p.url(), url);
    await readout([91, 47, 80]);
    await page("piano", "Play · Lower");
    await click("#run");
    await eq("#run", "Pause");
    await click("#run");
    await eq("#run", "Resume");
    await eq("#steps", "01 / 14");
    const walk = require("../web/r94/replay.json").steps;
    for (let i = 0; i < walk.length; i++) {
      stop();
      if (i) await click("#next");
      const step = walk[i];
      await eq("#title", step.title);
      await eq("#rev", "r" + step.values[0]);
      await readout(step.values.slice(1));
      await eq("#owners", ["No one", "APC", "P-85", "APC + P-85"][step.owners]);
      await eq("#voices", step.owners ? "1 gated · 1 sounding" : "0 gated · 0 sounding");
      if (i === 3) {
        assert.match(await text("#browser .local span"), /T 104/);
        assert.match(await text("#piano .local span"), /T 105/);
        await eq("#sync", "Behind");
      }
      if (i === 4) assert.match(await text("#events li:first-child"), /Stale edit/);
      if (i === 7) {
        await page("apc", "Choose · Tone");
        assert.equal((await lamp(25)).mode, "solid");
      }
      if (i === 10) {
        assert.equal(await lamp(32), null);
        await eq("#apc .connect", "Reconnect");
      }
      if (i === 12) {
        await page("apc", "Presets · Tone");
        await eq("#apc .rev", "r5");
      }
    }
    await eq("#counts", "1 stale edit · 2 old snapshots");
    await click("#reset");
    await click(".knob[data-cc='48']");
    await readout([92, 47, 80]);
    await click("#pause");
    await p.locator(".knob[data-cc='49']").press("ArrowRight");
    await readout([92, 48, 80]);
    await eq("#sync", "Behind");
    const lvl = p.locator('#sliders input[aria-label="Level"]');
    await lvl.press("ArrowRight");
    await eq("#level", "80");
    await eq("#title", "Stale edit · refreshed");
    await click("#pause");
    await click("#late");
    await eq("#title", "Old feedback ignored");
    await lvl.press("ArrowRight");
    await readout([92, 48, 81]);
    await eq("#rev", "r4");
    await page("apc", "Voice · Tone");
    await page("browser", "Controls · Level");
    await click("#apc .pedal");
    await p.locator("apc-key-25").focus();
    await p.keyboard.down("u");
    await eq("#owners", "APC");
    await p.keyboard.up("u");
    await eq("#apc .state", "B4 sustained");
    await click("#choose");
    await p.locator(pad(25)).tap();
    await page("apc", "Presets · Tone");
    await eq("#owners", "APC");
    await p.locator(pad(32)).tap();
    await readout([15, 19, 70]);
    await click("#edit");
    await p.locator("#outer button").nth(2).tap();
    await page("piano", "Edit · Upper");
    await p.locator("#outer button").last().tap();
    await readout([119, 104, 92]);
    await click("#piano .hold");
    await click("#piano .pedal");
    await click("#piano .hold");
    await eq("#owners", "APC + P-85");
    await click("#browser .hold");
    await click("#banks");
    await eq("#owners", "APC + P-85 + Browser");
    await page("piano", "Edit · Upper");
    await page("browser", "Presets · Level");
    await click("#apc .connect");
    await eq("#owners", "P-85 + Browser");
    await click("#presets button:nth-child(2)");
    await readout([91, 47, 80]);
    await click("#apc .connect");
    await page("apc", "Presets · Tone");
    assert.equal((await lamp(33)).color, "#4CFF88");
    await click("#edit");
    await click("#piano .pedal");
    await eq("#owners", "Browser");
    await click("#panic");
    await eq("#owners", "No one");
    await eq("#voices", "0 gated · 0 sounding");
    // Two real simultaneous touch contacts in Chromium. Release a control while the mode changes.
    await click("#reset");
    const cdp = await p.context().newCDPSession(p);
    const touch = async (type, points) =>
      cdp.send("Input.dispatchTouchEvent", { type, touchPoints: points });
    const point = async (sel, id) => {
      const box = await p.locator(sel).boundingBox();
      return { x: Math.floor(box.x + box.width * 0.5), y: Math.floor(box.y + box.height * 0.85), id };
    };
    await p.locator("#piano").scrollIntoViewIfNeeded();
    const low = await point("#outer button:last-child", 1),
      high = await point("#keys button:last-child", 2);
    await touch("touchStart", [low, high]);
    await eq("#owners", "P-85");
    assert.match(await text("#voices"), /2 gated/);
    await click("#edit");
    await touch("touchEnd", []);
    await eq("#owners", "No one");
    await eq("#rev", "r1");
    await p.locator("#keys button:last-child").press("Enter");
    await eq("#owners", "No one");
    await click("#browser .hold");
    await p.evaluate(() => window.dispatchEvent(new Event("blur")));
    await eq("#owners", "No one");
    await click("#choose");
    await click(pad(25));
    await click("#choose");
    await click(pad(24));
    await page("apc", "Voice · Drive");
    await click(pad(39));
    await eq("#drive", "127");
    await click("#reset");
    // Take over the same slider from the APC in the middle of a browser drag.
    const drive = p.locator('#sliders input[aria-label="Drive"]');
    await drive.scrollIntoViewIfNeeded();
    const box = await drive.boundingBox(),
      mid = box.y + box.height / 2;
    await p.mouse.move(box.x + box.width * 0.7, mid);
    await p.mouse.down();
    await p.mouse.move(box.x + box.width * 0.55, mid);
    await p.locator(".knob[data-cc='48']").evaluate((el) => el.click());
    const applied = await text("#drive");
    await p.mouse.move(box.x + box.width * 0.33, mid);
    await p.mouse.move(box.x + box.width * 0.18, mid);
    await eq("#drive", applied);
    await eq("#title", "Stale edit · refreshed");
    await p.mouse.up();
    await drive.press("ArrowRight");
    await eq("#drive", String(Number(applied) + 1));
    await click("#reset");
    for (const width of [1450, 1280, 950, 780, 390, 320]) {
      await p.setViewportSize({ width, height: 960 });
      assert.ok(
        await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
        "Overflow " + width,
      );
      if (width === 390) {
        await click("#choose");
        await p.locator(pad(25)).tap();
        await page("apc", "Presets · Drive");
      }
    }
    const labs = new URL("/minimidi", url).href;
    await p.route(labs, (r) => r.fulfill({ contentType: "text/html", body: "<h1>Labs</h1>" }));
    for (const mode of ["symbol", "keyboard"]) {
      await p.goto(url);
      await ready();
      assert.equal(await p.locator(".brand").getAttribute("href"), "/minimidi");
      assert.equal(await p.locator(".brand").getAttribute("aria-label"), "miniMIDI Labs");
      if (mode === "symbol") await click(".brand svg");
      else {
        await p.keyboard.press("Tab");
        assert.ok(await p.locator(".brand:focus").count());
        await p.keyboard.press("Enter");
      }
      await p.waitForURL(labs);
      await eq("h1", "Labs");
    }
    assert.deepEqual(errors, []);
    console.log(
      "Chromium OK · 14 replay states and checksums, both APC ports, P-85 pedal and multi-touch, keyboard, stale browser, disconnect and rejoin, blur, panic, six widths, both Labs links",
    );
  } finally {
    await b.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
