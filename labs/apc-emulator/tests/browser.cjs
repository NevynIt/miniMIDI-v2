// Run with Node and Playwright Chromium. The real examples load over file://.
// The authenticated path is a separate, intercepted navigation test.
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const corners = require("../fixtures/corners.json");
const gestures = require("../fixtures/gestures.json");
const file = name => path.resolve(__dirname, "..", name);
const url = name => pathToFileURL(file(name)).href;
const on = (n, v = 127) => [144, n, v];
const off = n => [128, n, 0];
const times = (count, fn) => Array.from({ length: count }, (_, i) => fn(i));
const key = (scope, index) => scope.locator(`[data-index="${index}"]`);
const pad = (scope, n) => scope.locator(`.pad[data-note="${n}"]`);

async function point(locator, id, height = .5) {
  const box = await locator.boundingBox();
  assert(box);
  return { id, x: box.x + box.width / 2, y: box.y + box.height * height };
}

async function observe(page) {
  await page.evaluate(() => {
    window.log = [];
    for (const device of document.querySelectorAll("apc-key-25")) {
      device.addEventListener("midioutput", e => {
        if (!Object.isFrozen(e.detail.bytes)) throw Error("mutable output");
        log.push(e.detail);
      });
    }
  });
}

async function expectOutput(page, expected) {
  const actual = await page.evaluate(() => log.splice(0));
  assert.deepEqual(actual.map(({ portId, bytes }) => [portId, bytes]), expected);
  for (const [i, event] of actual.entries()) {
    assert.equal(event.cable, typeof event.portId === "number" ? event.portId : +event.portId.endsWith(".panel"));
    assert(event.time > 1e12 && (!i || event.time >= actual[i - 1].time));
  }
}

async function controls(page) {
  await page.goto(url("web/index.html"));
  await observe(page);
  const device = page.locator("apc-key-25");
  const { keyboard, mouse } = page;
  assert.equal(await device.locator(".key").count(), 25);
  assert.equal(await device.locator(".black").count(), 10);
  assert.equal(await device.locator(".pad").count(), 40);
  assert.equal(await device.locator(".knob").count(), 8);
  assert.equal(await device.locator("button").count(), 25 + 40 + 8 + 20);
  assert.equal(await page.locator(".brand").isVisible(), true);
  assert.deepEqual(await device.evaluate(d => d.ports), { keybed: 0, panel: 1, feedback: 1 });

  await keyboard.down("q");
  const sustain = await point(device.locator(".sustain"));
  await mouse.move(sustain.x, sustain.y);
  await mouse.down();
  await keyboard.up("q");
  await mouse.up();
  await keyboard.down("Shift");
  await pad(device, 0).click();
  await keyboard.up("Shift");
  await device.locator(".knob").first().press("ArrowUp");
  await keyboard.press("ArrowDown");
  await device.locator(".play").click();
  await device.locator(".record").click();
  await expectOutput(page, gestures.events.map(e => [e.portId, e.bytes]));
  assert.match(await page.locator("#events li").first().innerText(), /80 5D 00.*Record off/s);

  const expected = [];
  for (const [i, shortcut] of Array.from("zsxdcvgbhnjmq2w3er5t6y7ui").entries()) {
    await keyboard.press(shortcut);
    expected.push([0, on(48 + i, 96)], [0, off(48 + i)]);
  }
  await expectOutput(page, expected);
  // Address by visual order, independent of the component's note attributes.
  const panel = [
    ...times(5, r => [...times(8, c => 32 - 8 * r + c), 82 + r]).flat(),
    ...times(8, i => 64 + i), 81,
  ];
  for (const [i, note] of panel.entries()) {
    await device.locator(".matrix button").nth(i).click();
    await expectOutput(page, [[1, on(note)], [1, off(note)]]);
  }
  for (const [selector, note] of [[".shift", 98], [".play", 91], [".record", 93]]) {
    await device.locator(selector).press("Space");
    await expectOutput(page, [[1, on(note)], [1, off(note)]]);
  }
  await pad(device, 32).focus();
  await keyboard.press("ArrowDown");
  await keyboard.press("ArrowRight");
  await keyboard.press("Enter");
  await expectOutput(page, [[1, on(25)], [1, off(25)]]);
  for (let i = 0; i < 8; i++) {
    const knob = device.locator(".knob").nth(i);
    const { x, y } = await point(knob);
    await mouse.move(x, y);
    await mouse.down();
    await mouse.move(x, y - 25);
    await mouse.move(x, y - 16);
    await mouse.up();
    await knob.press("ArrowLeft");
    await knob.press("ArrowRight");
    await expectOutput(page, [1, 1, 1, 127, 127, 1].map(v => [1, [176, 48 + i, v]]));
  }
  console.log("PASS direct file · 25 shortcuts, 40 pads, all panel notes, sustain and 8 relative knobs");

  await keyboard.down("q");
  await keyboard.down("q"); // auto repeat
  await device.locator(".up").click();
  await keyboard.up("q");
  await keyboard.press("q");
  await expectOutput(page, [[0, on(60, 96)], [0, off(60)], [0, on(72, 96)], [0, off(72)]]);
  for (let i = 0; i < 6; i++) await keyboard.press("]");
  assert.equal(await device.evaluate(d => d.octave), 5);
  await keyboard.press("t");
  await keyboard.press("i"); // Out of range
  for (let i = 0; i < 11; i++) await keyboard.press("[");
  await keyboard.press("z");
  await expectOutput(page, [[0, on(127, 96)], [0, off(127)], [0, on(0, 96)], [0, off(0)]]);
  await keyboard.down("[");
  await keyboard.press("]");
  await keyboard.up("[");
  assert.equal(await device.evaluate(d => d.octave), 0);
  await page.locator("#velocity").press("End");
  await page.locator("#focus").click();
  await keyboard.press("q");
  await expectOutput(page, [[0, on(60)], [0, off(60)]]);
  await page.locator("#clear-log").click();
  assert.equal(await page.locator("#events li").count(), 0);
  await page.locator("#help").click();
  assert(await page.locator("dialog").isVisible());
  await page.locator("dialog button").click();
  await page.waitForFunction(() => document.activeElement.matches("apc-key-25"));
  console.log("PASS octave limits, held pitch, simultaneous reset, velocity, repeat guard and example controls");
}

async function isolation(page) {
  await page.goto(url("example.html"));
  await observe(page);
  const a = page.locator("#a"), b = page.locator("#b");
  const { keyboard, mouse } = page;
  assert.equal(await a.evaluate(d => d.led(0).color), "#00FF00");
  assert.equal(await b.evaluate(d => d.led(0).color), "#FF0000");
  assert.equal(await a.evaluate(d => d.receive("b.lights", [150, 0, 0])), false);
  assert.equal(await a.evaluate(d => d.led(0).color), "#00FF00");
  await a.focus();
  await keyboard.down("q");
  await b.focus(); // moving focus releases the first controller
  await keyboard.up("q");
  await keyboard.press("q");
  await expectOutput(page, [["a.keys", on(60, 96)], ["a.keys", off(60)], ["b.keys", on(60, 96)], ["b.keys", off(60)]]);
  await a.locator(".up").click();
  assert.equal(await b.evaluate(d => d.octave), 0);
  await a.locator(".down").click();

  const cdp = await page.context().newCDPSession(page);
  const touch = (type, ...touchPoints) => cdp.send("Input.dispatchTouchEvent", { type, touchPoints });
  const q = await point(key(a, 12), 1, .84);
  const e = await point(key(a, 16), 2, .84);
  const shift = await point(a.locator(".shift"), 3);
  const pad0 = await point(pad(b, 0), 4);
  await touch("touchStart", q, e, shift, pad0);
  assert.equal(await a.locator("[aria-pressed]").count(), 3);
  assert.equal(await b.locator("[aria-pressed]").count(), 1);
  await touch("touchEnd");
  const chord = [["a.keys", on(60, 96)], ["a.keys", on(64, 96)], ["a.panel", on(98)], ["b.panel", on(0)]];
  const released = chord.map(([id, bytes]) => [id, off(bytes[1])]);
  await expectOutput(page, [...chord, ...released]);

  await keyboard.down("q");
  await touch("touchStart", q, e);
  await touch("touchCancel");
  assert.equal(await a.locator("[aria-pressed]").count(), 1);
  await keyboard.up("q");
  await expectOutput(page, [...chord.slice(0, 2), released[1], released[0]]);
  await touch("touchStart", await point(a.locator(".up"), 1), await point(a.locator(".down"), 2));
  await touch("touchEnd");
  assert.equal(await a.evaluate(d => d.octave), 0);
  await touch("touchStart", await point(a.locator(".sustain"), 1), e, shift);
  await page.evaluate(() => window.dispatchEvent(new Event("blur")));
  await touch("touchEnd");
  await expectOutput(page, [["a.keys", [176, 64, 127]], chord[1], chord[2], ["a.keys", [176, 64, 0]], released[1], released[2]]);
  assert.equal(await page.locator("apc-key-25 [aria-pressed]").count(), 0);
  await cdp.detach();
  console.log("PASS two independent devices · four concurrent CDP touches, both octaves, multiple owners, touchcancel and blur");

  await b.focus();
  await keyboard.down("z");
  await keyboard.press("Escape");
  await keyboard.up("z");
  await keyboard.down("w");
  await page.evaluate(() => window.dispatchEvent(new Event("pagehide")));
  await keyboard.up("w");
  await expectOutput(page, [["b.keys", on(48, 96)], ["b.keys", off(48)], ["b.keys", on(62, 96)], ["b.keys", off(62)]]);
  await keyboard.down("w");
  await page.evaluate(() => {
    Object.defineProperty(document, "hidden", { configurable: true, value: true });
    document.dispatchEvent(new Event("visibilitychange"));
    delete document.hidden;
  });
  await expectOutput(page, [["b.keys", on(62, 96)], ["b.keys", off(62)]]);
  await keyboard.up("w");
  await a.evaluate(d => d.addEventListener("pointerdown", e => {
    const target = e.composedPath()[0];
    window.lost = () => target.releasePointerCapture(e.pointerId);
  }, { once: true }));
  await mouse.move(q.x, q.y);
  await mouse.down();
  await mouse.move(q.x, q.y - 2);
  await page.evaluate(() => lost());
  await mouse.move(0, 0);
  await expectOutput(page, [chord[0], released[0]]);
  await mouse.up();

  await a.focus();
  await keyboard.down("q");
  await a.evaluate(d => { d.ports = { keybed: 0, panel: 1, feedback: "1" }; });
  await keyboard.up("q");
  await expectOutput(page, [chord[0], released[0]]);
  assert.equal(await a.evaluate(d => d.led(0)), null);
  assert.equal(await a.evaluate(d => d.receive(1, [150, 0, 21])), false);
  assert.equal(await a.evaluate(d => d.receive("1", new Uint8Array([150, 0, 21]))), true);
  await keyboard.down("e");
  await a.evaluate(d => d.remove());
  await keyboard.up("e");
  await expectOutput(page, [[0, on(64, 96)], [0, off(64)]]);
  assert.equal(await b.evaluate(d => d.led(0).color), "#FF0000");
  console.log("PASS focus transfer, Escape, pagehide, hidden, lost capture, port change and removal · no duplicate releases");
}

async function feedback(page) {
  await page.goto(url("web/index.html"));
  await observe(page);
  const device = page.locator("apc-key-25");
  const receive = bytes => device.evaluate((d, bytes) => d.receive(1, bytes), bytes);
  const led = n => device.evaluate((d, n) => d.led(n), n);
  const lights = () => device.locator("[data-led]").count();
  await page.click("#clear-leds");
  assert.equal(await lights(), 0);
  for (let pass = 0; pass < 2; pass++) {
    for (const step of corners.steps) {
      for (const message of step.messages) assert(await receive(message));
      assert.equal(await lights(), step.lit === null ? 0 : 1);
      if (step.lit !== null) assert.equal((await led(step.lit)).color, step.color);
    }
  }
  for (let i = 0; i < 128; i++) {
    assert(await receive([150, 0, i]));
    const state = await led(0);
    if (!i) assert.equal(state, null);
    else assert.match(state.color, /^#[0-9A-F]{6}$/);
  }
  assert.equal((await led(0)).color, "#4B1502");
  for (const [i, brightness] of [10, 25, 50, 65, 75, 90, 100].entries()) {
    assert(await receive([144 + i, 0, 5]));
    assert.deepEqual(await led(0), { note: 0, color: "#FF0000", brightness, mode: "solid" });
  }
  for (const [i, division] of [16, 8, 4, 2, 24, 16, 8, 4, 2].entries()) {
    const bytes = [151 + i, 0, 21];
    assert(await receive(bytes));
    assert.deepEqual(await led(0), { note: 0, color: "#00FF00", brightness: 100, mode: i < 4 ? "pulse" : "blink", division });
    assert.equal(await device.evaluate((d, bytes) => {
      const cap = d.shadowRoot.querySelector('[data-note="0"] .cap');
      const [old] = cap.getAnimations();
      d.receive(1, bytes);
      if (cap.getAnimations()[0] !== old) throw Error("duplicate restarted the effect");
      return old.effect.getTiming().duration;
    }, bytes), 2000 / division);
  }
  await device.evaluate(d => { d.externalClock = true; });
  assert(await receive([158, 0, 21]));
  assert(await receive([250])); // MIDI Start
  const opacity = () => pad(device, 0).locator(".cap").evaluate(el => Number(getComputedStyle(el).opacity));
  assert.equal(await opacity(), 1);
  for (let i = 0; i < 12; i++) assert(await receive([248]));
  assert(await opacity() < .1);
  for (let i = 0; i < 12; i++) assert(await receive([248]));
  assert.equal(await opacity(), 1);
  await device.evaluate(d => { d.externalClock = false; });
  assert(await receive([150, 0, 5]));
  assert.equal(await device.evaluate(d => d.shadowRoot.getAnimations().length), 0);
  assert(await receive([134, 0, 64]));
  assert.equal(await led(0), null);

  for (const [n, color] of [[64, "#FF0000"], [71, "#FF0000"], [82, "#00FF00"], [86, "#00FF00"],
    [91, "#00FF00"], [93, "#FF0000"]]) {
    assert(await receive([144, n, 2]));
    assert.equal((await led(n)).mode, "blink");
    assert.equal((await led(n)).color, color);
    assert(await receive([144, n, 127]));
    assert.equal((await led(n)).mode, "solid");
    assert(await receive([144, n, 0]));
    assert.equal(await led(n), null);
  }
  const header = [240, 71, 127, 78, 36, 0, 16];
  const rgb = [...header, 0, 5, 1, 127, 0, 0, 0, 0, 3, 10, 0, 0, 1, 0, 0, 127, 247];
  assert(await receive(rgb));
  assert.equal(await lights(), 11);
  assert.equal((await led(2)).color, "#FF0000");
  assert.equal((await led(3)).color, "#00807F");
  assert.equal((await led(10)).color, "#00807F");
  const badRange = [...rgb];
  badRange[16] = 40;
  const badComponent = [...rgb];
  badComponent[17] = 2;
  for (const bytes of [null, [], "96 00 05", [150, 0], [150, 0, 128], [150, 0, -1], [150, 1.5, 5],
    [176, 48, 1], [150, 40, 21], [144, 81, 1], [145, 64, 1], [144, 98, 1], [150, 0, 0, 150, 40, 0],
    badRange, badComponent, rgb.slice(0, -1), [...header, 247]]) {
    assert.equal(await receive(bytes), false, JSON.stringify(bytes));
  }
  assert.equal((await led(0)).color, "#FF0000");
  assert.equal((await led(3)).color, "#00807F");
  assert(await receive(times(40, i => [150, i, 21]).flat()));
  assert.equal(await lights(), 40);
  assert(await receive(times(40, i => [150, i, 0]).flat()));
  assert.equal(await lights(), 0);
  const fixedBulk = [...times(8, i => 64 + i), ...times(5, i => 82 + i), 81, 91];
  assert(await receive(fixedBulk.flatMap(n => [144, n, 1])));
  assert.equal(await lights(), 14);
  assert.equal(await led(81), null);
  assert(await receive(fixedBulk.flatMap(n => [144, n, 0])));
  assert.equal(await lights(), 0);
  await expectOutput(page, []);
  console.log("PASS dual replay, 128 palette indices, 16 behaviors, clock, fixed LEDs, bulk and RGB SysEx, invalid input, no echo");
}

async function example(page) {
  await page.clock.install();
  await page.goto(url("web/index.html"));
  await observe(page);
  await page.locator("#hex").fill("96 00 05");
  await page.locator("#hex").press("Enter");
  const device = page.locator("apc-key-25");
  assert.equal(await device.evaluate(d => d.led(0).color), "#FF0000");
  await page.locator("#hex").fill("96 00 zz");
  await page.click("button[type=submit]");
  assert.match(await page.locator("#result").innerText(), /Use LED bytes/);
  assert.equal(await device.evaluate(d => d.led(0).color), "#FF0000");
  await device.evaluate(d => {
    window.received = [];
    const receive = d.receive.bind(d);
    d.receive = (id, bytes) => {
      received.push([id, bytes]);
      return receive(id, bytes);
    };
  });
  await page.click("#corners");
  let time = 0;
  for (const step of corners.steps) {
    if (time < step.atMs) await page.clock.fastForward(step.atMs - time);
    time = step.atMs;
    assert.deepEqual(await page.evaluate(() => received.splice(0)), step.messages.map(bytes => [corners.portId, bytes]));
    const lit = await device.locator("[data-led]").evaluateAll(els => els.map(el => Number(el.dataset.note)));
    assert.deepEqual(lit, step.lit === null ? [] : [step.lit]);
  }
  await page.click("#corners");
  await page.click("#clear-leds");
  await page.clock.fastForward(2500);
  assert.equal(await device.locator("[data-led]").count(), 0);
  await page.click("#colors");
  assert.equal(await device.evaluate(d => d.led(0).color), "#88FF4C");
  await expectOutput(page, []);
  console.log("PASS manual hex, error, clear, preset, cancellation and all timed demo writes match corners.json");
}

async function standalone(page) {
  await page.goto(url("build/APC-Key-25.html"));
  await observe(page);
  await page.keyboard.press("q");
  await expectOutput(page, [[0, on(60, 96)], [0, off(60)]]);
  const pending = page.waitForEvent("download");
  await page.click(".download");
  const download = await pending;
  assert.equal(download.suggestedFilename(), "apc-key-25.js");
  assert.deepEqual(fs.readFileSync(await download.path()), fs.readFileSync(file("web/apc-key-25.js")));
  console.log("PASS packed single HTML file · embedded JS download matches the source byte for byte");
}

async function hosted(browser) {
  // Emulate prefix stripping and the index locally, without contacting the proxy.
  const page = await browser.newPage({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true });
  const index = "https://labs.invalid/minimidi";
  const prefix = index + "/apc-emulator/";
  await page.route("**/*", route => {
    const target = route.request().url();
    if (target === index) return route.fulfill({ contentType: "text/html", body: "<title>Labs stub</title>" });
    assert(target.startsWith(prefix), target);
    return route.fulfill({ path: file("web/" + (target.slice(prefix.length) || "index.html")) });
  });
  for (const input of ["symbol", "Enter"]) {
    await page.goto(prefix);
    await page.waitForFunction(() => customElements.get("apc-key-25"));
    const home = page.getByRole("link", { name: "miniMIDI Labs" });
    if (input === "symbol") {
      for (const width of [320, 390, 768, 1024, 1280, 1440]) {
        await page.setViewportSize({ width, height: 844 });
        assert(await page.evaluate(() => {
          const elements = document.querySelectorAll("body, aside, aside section, .presets");
          return document.documentElement.scrollWidth <= innerWidth &&
            Array.from(elements).every(el => el.scrollWidth <= el.clientWidth + 1);
        }), `horizontal overflow at ${width}px`);
      }
      await page.setViewportSize({ width: 390, height: 844 });
      await page.tap("#help");
      assert.equal(await page.locator("dialog").evaluate(el => el.scrollTop), 0);
      await page.tap("dialog button");
      await pad(page, 0).tap();
      assert.match(await page.locator("#events li").first().innerText(), /80 00 00/);
      await home.locator("svg").click();
    } else {
      await home.press("Enter");
    }
    await page.waitForURL(index);
    assert.equal(await page.title(), "Labs stub");
  }
  await page.close();
  console.log("PASS hosted path stub · relative assets, 320–1440 px, mobile tap, Labs symbol click and Enter");
}

(async () => {
  const browser = await chromium.launch({ args: ["--mute-audio", "--disable-audio-output"] });
  try {
    console.log("Chromium", browser.version());
    const page = await browser.newPage({ viewport: { width: 1680, height: 1040 }, hasTouch: true, offline: true });
    const errors = [], remote = [];
    page.setDefaultTimeout(5000);
    page.on("pageerror", e => errors.push(e.message));
    page.on("request", req => { if (!req.url().startsWith("file:")) remote.push(req.url()); });
    await controls(page);
    await isolation(page);
    await feedback(page);
    await standalone(page);
    await example(page);
    assert.deepEqual(errors, []);
    assert.deepEqual(remote, []);
    await hosted(browser);
    const size = fs.statSync(file("web/apc-key-25.js")).size;
    console.log(`PASS no page errors or non-file requests offline · component ${size} bytes`);
  } finally {
    await browser.close();
  }
})().catch(e => { console.error(e); process.exitCode = 1; });
