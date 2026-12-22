const assert = require("node:assert/strict");
const { chromium } = require("playwright");
const url = process.env.R135_URL || "http://127.0.0.1:8103/";
(async () => {
  const b = await chromium.launch({
    args: ["--mute-audio", "--disable-audio-input", "--disable-audio-output"],
  });
  try {
    const p = await b.newPage({ viewport: { width: 1380, height: 940 }, hasTouch: true });
    const errors = [];
    p.on("pageerror", (e) => errors.push(e.message));
    p.on("console", (e) => {
      if (e.type() === "error") errors.push(e.text());
    });
    p.setDefaultTimeout(5200);
    await p.addInitScript(() => {
      window.testAudio = { contexts: 0, nonzero: 0, cleared: 0 };
      window.AudioContext = class extends AudioContext {
        constructor(opts) {
          super({ ...opts, sinkId: { type: "none" } });
          ++testAudio.contexts;
        }
        createBufferSource() {
          const s = super.createBufferSource(),
            start = s.start.bind(s),
            disconnect = s.disconnect.bind(s);
          s.start = (...args) => {
            if (s.buffer.getChannelData(0).some((v) => v !== 0)) ++testAudio.nonzero;
            start(...args);
          };
          s.disconnect = () => {
            ++testAudio.cleared;
            disconnect();
          };
          return s;
        }
      };
    });
    const text = (sel) => p.locator(sel).innerText();
    const wait = (sel, t) =>
      p.waitForFunction(([s, t]) => document.querySelector(s)?.textContent.includes(t), [sel, t]);
    const pad = (n) => p.locator('apc-key-25 .pad[data-note="' + n + '"]');
    const card = (name) => p.locator("#items button").filter({ hasText: name }).first();
    await p.goto(url);
    await p.getByRole("link", { name: "Instrument library", exact: true }).click();
    await wait("#wire", "SIMULATED");
    await wait("#pick", "Reed.sf2");
    assert.equal(await text("#live"), "Built-in Reed");
    assert.equal(await p.evaluate(() => testAudio.contexts), 0);
    assert.equal(await p.locator(".brand").getAttribute("href"), "/minimidi");
    assert.equal(await p.locator("#items button").count(), 6);
    await p.waitForFunction(
      () =>
        document
          .querySelector("#oled")
          .getContext("2d")
          .getImageData(0, 0, 128, 64)
          .data.filter((x, i) => i % 4 === 0 && x > 100).length > 400,
    );
    await p.screenshot({ path: "build/r135/desktop.png", fullPage: true });
    await p.click("#sound");
    await wait("#sound", "Mute sound");
    await p.click("#focus");
    await p.keyboard.down("q");
    await p.waitForFunction(() => testAudio.nonzero > 0);
    await p.click("#enter");
    await wait("#folder", "Reed.sf2");
    await p.click("#enter");
    await wait("#status", "Loading");
    assert.equal(await text("#live"), "Built-in Reed");
    assert.ok(await p.evaluate(() => document.activeElement.localName === "apc-key-25"));
    await wait("#status", "Ready");
    assert.equal(await text("#live"), "Reed");
    await p.keyboard.up("q");
    await p.click("#up");
    await card("Halo").click();
    await wait("#pick", "Halo");
    await p.click("#pedal");
    await p.keyboard.down("q");
    await p.waitForTimeout(35);
    await p.keyboard.up("q");
    await wait("#voices", "1 sample voice");
    await p.click("#enter");
    await wait("#status", "Loading");
    await wait("#live", "Halo");
    await p.keyboard.down("w");
    await wait("#voices", "2 sample voices");
    await p.keyboard.up("w");
    await p.click("#pedal");
    await wait("#voices", "0 sample voices");
    await p.check("#missing");
    await card("Pocket").click();
    await wait("#pick", "Pocket");
    await p.click("#enter");
    await wait("#status", "FILE MISSING");
    assert.equal(await text("#live"), "Halo");
    await p.click("#enter");
    await wait("#status", "Loading");
    await p.click("#cancel");
    await wait("#status", "Cancelled");
    assert.equal(await text("#live"), "Halo");
    await p.click("#enter");
    await wait("#live", "Pocket");
    await wait("#mapping", "trimmed");
    await p.click("#chord");
    await wait("#voices", "2 sample voices");
    await p.click("#stock");
    await wait("#live", "Built-in");
    await pad(35).tap();
    await wait("#pick", "Night Atlas");
    await pad(7).tap();
    await wait("#folder", "Night Atlas");
    await wait("#counter", "1 / 384");
    await p.waitForFunction(() => document.querySelectorAll("#items button").length === 32);
    await p.getByRole("button", { name: "Next bank", exact: true }).click();
    await wait("#counter", "129 / 384");
    await p.getByRole("button", { name: "Next page", exact: true }).click();
    await wait("#counter", "161 / 384");
    await wait("#status", "B001 P032");
    await p.locator("apc-key-25 .knob").first().press("ArrowUp");
    await wait("#status", "B001 P033");
    await p.getByRole("button", { name: "Send MIDI" }).click();
    await wait("#counter", "232 / 384");
    await wait("#mapping", "B001 P103");
    await p.fill("#bank", "12");
    await p.click("#program button");
    await wait("#status", "NO PROGRAM");
    assert.ok((await text("#mapping")).includes("B001 P103"));
    await p.click("#enter");
    await wait("#status", "B001 P103");
    await p.click("#stock");
    await wait("#live", "Built-in");
    await p.check("#slow");
    await p.check("#absent");
    await wait("#wire", "ABSENT");
    await p.click("#play");
    await p.click("#enter");
    await wait("#status", "Loading");
    await wait("#beat", "Step");
    await p.click("#panic");
    await wait("#status", "Panic");
    assert.equal(await text("#live"), "Built-in Reed");
    await p.uncheck("#absent");
    await wait("#wire", "SIMULATED");
    await p.click("#play");
    await wait("#beat", "Step");
    await p.click("#stop");
    await p.click("#sound");
    await wait("#sound", "Enable sound");
    assert.ok(
      await p.evaluate(() => testAudio.cleared > 0 && localStorage.getItem("minimidi.sound") === "off"),
    );
    await p.click("[data-page='35']");
    await wait("#folder", "Scenes");
    await p.click("[data-page='28']");
    await wait("#folder", "Night Atlas");
    await p.uncheck("#labels");
    await p.waitForFunction(
      () => !document.querySelector("apc-key-25").shadowRoot.querySelector(".pad[data-caption]"),
    );
    await p.check("#labels");
    await p.click("#up");
    await wait("#folder", "LIBRARY");
    await card("Sessions").click();
    await wait("#pick", "Sessions");
    for (const folder of ["Sessions", "After midnight", "Kept", "Stage recordings"]) {
      await p.click("#enter");
      await wait("#folder", folder);
    }
    await wait("#pick", "East");
    await p.locator("apc-key-25 .track[data-note='65']").tap();
    await wait("#pick", "West");
    await p.waitForFunction(() =>
      document.querySelector("#oled").getAttribute("aria-label").includes("WEST"),
    );
    for (const width of [320, 390, 768, 1024, 1440]) {
      await p.setViewportSize({ width, height: 844 });
      await p.waitForTimeout(65);
      const size = await p.evaluate(() => [document.documentElement.scrollWidth, innerWidth]);
      assert.ok(size[0] <= size[1], size);
      if (width === 390) await p.screenshot({ path: "build/r135/mobile.png", fullPage: true });
    }
    assert.deepEqual(errors, []);
    await p.route("**/minimidi", (route) => route.fulfill({ contentType: "text/html", body: "Labs" }));
    await p.locator(".brand").press("Enter");
    await p.waitForURL("**/minimidi");
    console.log(
      "Muted Chromium passed · live keyboard and sustain, bank and page, fault and retry, Panic, mute, labels, OLED recovery, 320–1440 px, Labs return",
      url,
    );
  } finally {
    await b.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
