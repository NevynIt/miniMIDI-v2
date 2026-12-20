// Play the rendered controller. Never open a MIDI port or an audio device.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { chromium } = require("playwright");
const root = path.resolve(__dirname, "..");
const packed = pathToFileURL(path.join(root, "build/APC-Night-8.html")).href;
const fixture = fs.readFileSync(path.join(root, "web/set/r61.json"));
const index = "https://lab.invalid/minimidi";
const prefix = index + "/apc-emulator/";
const shot = (name) => path.join(root, "build/r78/" + name + ".png");

async function visit(browser, url) {
  const local = url === packed,
    hosted = url === prefix;
  const page = await browser.newPage({
    offline: local,
    hasTouch: true,
    viewport: { width: 1366, height: 1010 },
  });
  page.setDefaultTimeout(4500);
  const errors = [];
  page.on("pageerror", (err) => errors.push(err.message));
  page.on("console", (msg) => {
    if (msg.type() === "error") errors.push(msg.text());
  });
  page.on("request", (r) => {
    if (local && !r.url().startsWith("file:")) errors.push(r.url().slice(0, 120));
  });
  page.on("response", (r) => {
    if (r.status() >= 400) errors.push(r.url());
  });
  if (hosted)
    await page.route("**/*", (route) => {
      const href = route.request().url();
      if (href === index) return route.fulfill({ contentType: "text/html", body: "<title>Labs</title>" });
      assert(href.startsWith(prefix), href);
      return route.fulfill({ path: path.join(root, "web", href.slice(prefix.length) || "index.html") });
    });
  await page.addInitScript(() => {
    window.denied = 0;
    const forbidden = () => {
      window.denied++;
      throw Error("physical device request");
    };
    Object.defineProperty(navigator, "requestMIDIAccess", { value: forbidden });
    if (navigator.mediaDevices)
      Object.defineProperty(navigator.mediaDevices, "getUserMedia", { value: forbidden });
    window.out = { buffers: 0, peak: 0, rate: 0 };
    const orig = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      out.buffers++;
      out.rate = this.buffer.sampleRate;
      for (const v of this.buffer.getChannelData(0)) out.peak = Math.max(out.peak, Math.abs(v));
      return orig.apply(this, args);
    };
  });
  const tap = (n) => page.tap('apc-key-25 .pad[data-note="' + n + '"]');
  const track = (n) => page.tap('apc-key-25 .track[data-note="' + (63 + n) + '"]');
  const go = (n) => page.click('[data-go="' + n + '"]');
  const read = (selector) => page.locator(selector).textContent();
  const oled = () => page.getAttribute("#oled", "aria-label");
  const active = () => page.getAttribute("main", "data-page");
  const ready = async () => {
    await page.waitForSelector("apc-key-25");
    assert.equal(await page.locator("apc-key-25 .pad").count(), 40);
    assert.equal(await page.locator("apc-key-25 .key").count(), 25);
    assert.equal(await active(), "6");
    assert.deepEqual(errors, []);
  };
  try {
    await page.goto(url);
    if (!local) {
      await page.click(".night-link");
      await page.waitForURL("**/set.html");
    }
    await ready();
    assert.equal(await page.locator(".brand").isVisible(), !local);
    assert.match(await oled(), /POCKET/);
    if (hosted) {
      await page.screenshot({ path: shot("desktop"), fullPage: true });
      const pdf = await page.pdf({
        path: path.join(root, "build/APC-Night-8-card.pdf"),
        preferCSSPageSize: true,
        printBackground: true,
      });
      assert.equal(pdf.toString("latin1").match(/\/Type \/Page\b/g).length, 1);
      await page.emulateMedia({ media: "print" });
      await page.locator("details").evaluate((el) => (el.open = true));
      await page.setViewportSize({ width: 700, height: 1010 });
      await page.screenshot({ path: shot("print"), fullPage: true });
      await page.emulateMedia({ media: "screen" });
      await page.locator("details").evaluate((el) => (el.open = false));
      await page.setViewportSize({ width: 1366, height: 1010 });
    }
    await page.click("#sound");
    await page.waitForFunction(() => window.out.buffers > 2);
    assert.equal((await page.evaluate(() => out)).peak, 0);
    if (hosted) {
      await page.click("#try");
      await page.waitForFunction(
        () => document.querySelector("#message").textContent === "Ride / 127",
        {},
        { timeout: 9500 }
      );
      await page.waitForFunction(() => document.querySelector("#try").textContent === "Hear all 32");
      await go(24);
      await page.click("#try");
      await page.waitForFunction(() =>
        document.querySelector("#zoneNote").textContent.includes("Sustaining")
      );
      await page.waitForFunction(() => document.querySelector("#try").textContent === "Hear both sides");
      await go(38);
    }
    await tap(16);
    await page.waitForFunction(() => out.peak > 0.02);
    assert.equal((await page.evaluate(() => out)).rate, 48000);
    assert.match(await read("#message"), /Kick . 32/);
    await tap(34);
    assert.match(await oled(), /LOW/);
    await page.click("#focus");
    await page.keyboard.down("m");
    await page.keyboard.down("q");
    assert.match(await read("#zoneNote"), /2 held/);
    await page.click("#pedal");
    await page.keyboard.up("m");
    await page.keyboard.up("q");
    await page.keyboard.down("Shift");
    await page.tap('apc-key-25 .scene[data-note="86"]');
    await page.keyboard.up("Shift");
    assert.match(await oled(), /CHOOSE A PAGE/);
    await tap(24);
    assert.equal(await active(), "8");
    assert.match(await oled(), /SUSTAIN/);
    await page.click("#pedal");
    assert.match(await oled(), /PEDAL UP/);
    await tap(34);
    await tap(21);
    await tap(39);
    assert.match(await read("#left"), /Soft/);
    assert.match(await read("#zoneNote"), /Split 61/);
    await go(35);
    await tap(33);
    await page.click("#rec");
    assert.match(await oled(), /ARM T4/);
    await page.keyboard.down("u");
    await page.waitForTimeout(100);
    await page.keyboard.up("u");
    assert.match(await oled(), /REC T4/);
    await page.click("#rec");
    await tap(1);
    assert.match(await oled(), /NEXT BAR/);
    await page.waitForFunction(() =>
      document.querySelector("#oled").getAttribute("aria-label").includes("BREAK · T4")
    );
    await page.click("#stop");
    await go(36);
    await page.click("#try");
    assert.match(await read("#fx"), /Main 75%/);
    await go(39);
    await page.click("#sampleName");
    assert.match(await oled(), /SAVE NEW.*JAZZ 90/);
    await tap(13);
    assert.match(await oled(), /SAVE AS/);
    await tap(7);
    const c = page.locator('apc-key-25 .track[data-note="64"]');
    const box = await c.boundingBox();
    await page.mouse.move(box.x + 5, box.y + 5);
    await page.mouse.down();
    await c.dispatchEvent("pointercancel", { pointerId: 1, pointerType: "mouse" });
    await page.mouse.up();
    assert.match(await oled(), /SAVE NEW/);
    assert.equal(await read("#current"), "NIGHT 8 *");
    await track(1);
    assert.match(await oled(), /JAZZ 90.*SAVED/);
    await page.waitForFunction(() =>
      document.querySelector("#cardStatus").innerText.startsWith("Saved in")
    );
    if (hosted) await page.screenshot({ path: shot("saved"), fullPage: true });
    await page.reload();
    await ready();
    assert.equal(await read("#current"), "NIGHT 8");
    await go(39);
    await page.selectOption("#directory", "1");
    await page.click("#load");
    await track(4);
    assert.match(await read("#message"), /Loaded JAZZ 90/);
    assert.match(await read("#fx"), /Dry .* Main 75%/);
    assert.match(await read("#zoneNote"), /Split 61/);
    assert.match(await read("#kit"), /Low/);
    assert.match(await read("#level"), /First note/);
    await go(35);
    assert.match(await oled(), /T4 . 2 EVENTS/);
    await go(39);
    await page.click("#mark");
    await page.click("#try");
    await page.waitForFunction(() =>
      document.querySelector("#cardStatus").innerText.startsWith("Saved in")
    );
    await page.click("#restart");
    await page.click("#resetDialog button[value=restart]");
    await page.waitForSelector('main[data-page="6"]');
    assert.equal(await read("#current"), "JAZZ 90");
    assert.match(await oled(), /STOP . FIRST NOTE/);
    await page.click("#focus");
    await page.keyboard.down("u");
    await page.evaluate(() => window.dispatchEvent(new Event("blur")));
    await page.keyboard.up("u");
    assert.match(await read("#zoneNote"), /0 held/);
    await page.click("#panic");
    assert.match(await oled(), /PANIC/);
    await page.click("#panic");
    if (hosted) {
      assert.equal(
        await page.evaluate(
          async () => await (await fetch(document.querySelector("#replay").href)).text()
        ),
        fixture.toString()
      );
    } else {
      const download = page.waitForEvent("download");
      await page.click("#replay");
      assert.deepEqual(fs.readFileSync(await (await download).path()), fixture);
    }
    assert.equal(await page.evaluate(() => denied), 0);
    assert.deepEqual(errors, []);
    for (const width of [1440, 1111, 1024, 810, 620, 390, 320]) {
      await page.setViewportSize({ width, height: 900 });
      await go(39);
      await page.click("#save");
      const widthUsed = await page.evaluate(() => document.documentElement.scrollWidth);
      assert(widthUsed <= width + 1, [width, widthUsed].join(" vs "));
      if (hosted && width === 390) await page.screenshot({ path: shot("mobile"), fullPage: true });
      await tap(13);
      await go(38);
    }
    if (hosted) {
      for (const action of ["tap", "Enter"]) {
        await page.goto(prefix + "set.html");
        await ready();
        const brand = page.getByRole("link", { name: "miniMIDI Labs" });
        if (action === "tap") await brand.locator("svg").tap();
        else await brand.press("Enter");
        await page.waitForURL(index);
      }
    }
    console.log(
      local ? "packed" : url,
      " · sample buffers, held keys, shortcut, take, bar break, cancellation, save, refresh, load, boot, download and 7 widths passed"
    );
  } catch (err) {
    console.error(url, errors, (await page.locator("body").innerText()).slice(0, 840));
    await page.screenshot({ path: shot("problem"), fullPage: true });
    throw err;
  } finally {
    await page.close();
  }
}
(async () => {
  const browser = await chromium.launch({ args: ["--disable-audio-output", "--mute-audio"] });
  try {
    await Promise.all(
      [packed, prefix, process.env.APC_LIVE_URL].filter(Boolean).map((url) => visit(browser, url))
    );
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
