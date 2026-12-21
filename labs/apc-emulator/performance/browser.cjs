const { chromium } = require("playwright"),
  assert = require("node:assert/strict");
const { pathToFileURL } = require("node:url");
const path = require("node:path");
(async () => {
  const browser = await chromium.launch({
    args: ["--mute-audio", "--disable-audio-input", "--disable-audio-output"],
  });
  const urls = [
    process.env.LIVE_URL || "http://127.0.0.1:8103/live/",
    pathToFileURL(path.resolve("build/live/APC-Live.html")).href,
  ];
  try {
    for (const url of urls) {
      const p = await browser.newPage({ viewport: { width: 1380, height: 950 }, hasTouch: true });
      p.setDefaultTimeout(3800);
      const errors = [];
      p.on("pageerror", (e) => errors.push(e.message));
      await p.addInitScript(() => {
        window.test = { ports: 0, opened: 0, bytes: [], energy: 0, stopped: 0 };
        window.AudioContext = class extends AudioContext {
          constructor(opts) {
            super({ ...opts, sinkId: { type: "none" } });
            test.opened++;
          }
          createBufferSource() {
            const s = super.createBufferSource(),
              start = s.start.bind(s),
              stop = s.stop.bind(s);
            s.start = (...args) => {
              for (const x of s.buffer.getChannelData(0)) test.energy += x * x;
              start(...args);
            };
            s.stop = (...args) => {
              test.stopped++;
              stop(...args);
            };
            return s;
          }
        };
        const port = (id) => ({
          id,
          name: id,
          state: "connected",
          open: async () => {},
          close: async () => {},
          send: (b) => test.bytes.push(b),
        });
        const map = (...names) => new Map(names.map((n) => [n, port(n)]));
        const access = (window.access = { inputs: map("Keys", "Panel", "Guest"), outputs: map("LED") });
        Object.defineProperty(navigator, "requestMIDIAccess", {
          value: async (opts) => {
            if (opts.sysex) throw Error("sysex");
            test.ports++;
            return access;
          },
        });
      });
      const click = (s) => p.locator(s).first().click(),
        txt = (s) => p.locator(s).first().innerText();
      const pad = (i) => p.locator("apc-key-25 .pad").nth(i);
      const page = (i) =>
        p
          .locator("#views button")
          .filter({ hasText: new RegExp("^" + i + "$") })
          .click();
      const shift = async (n) => {
        await p.keyboard.down("Shift");
        await click('[data-note="' + n + '"]');
        await p.keyboard.up("Shift");
      };
      try {
        await p.goto(url);
        await p.waitForFunction(() => document.querySelector("#status").textContent.startsWith("Virtual"));
        assert.equal(await txt("#sound"), "Enable sound");
        assert.equal(await p.evaluate(() => test.opened + test.ports), 0);
        await click("#sound");
        await click("#play");
        await p.waitForFunction(() => test.energy > 5);
        await click("#focus");
        await p.keyboard.press("Shift");
        assert.equal(await txt("#view"), "Pages");
        await pad(3).click();
        assert.equal(await txt("#view"), "Scenes");
        const part = p.locator('[data-note="66"]');
        assert.equal(await part.getAttribute("data-led"), "solid");
        await part.click();
        assert.equal(await part.getAttribute("data-led"), "blink");
        await p.locator('[data-note="66"]:not([data-led])').waitFor();
        assert.match(await part.getAttribute("aria-label"), /Restart/);
        await part.click();
        assert.equal(await part.getAttribute("data-led"), "blink");
        await p.locator('[data-note="66"][data-led=solid]').waitFor();
        assert.match(await part.getAttribute("aria-label"), /Stop/);
        await shift(84);
        assert.equal(await p.inputValue("#trackMode"), "2");
        assert.equal(await txt("#view"), "Scenes");
        await click('[data-note="66"]');
        assert.ok(
          await p
            .locator("#strip button")
            .nth(2)
            .evaluate((b) => b.classList.contains("off")),
        );
        await click('[data-note="66"]');
        await shift(70);
        assert.equal(await p.inputValue("#bank"), "2");
        await shift(70);
        assert.equal(await p.inputValue("#bank"), "4");
        await shift(34);
        assert.equal(await txt("#view"), "Scenes");
        await page("Steps");
        await pad(35).click();
        assert.match(await txt("#title"), /Beat 4/);
        await click('[data-note="86"]');
        assert.equal(await txt("#view"), "32 steps");
        await pad(2).click();
        await pad(23).hover();
        await p.mouse.down();
        await p.keyboard.press("q");
        await p.mouse.up();
        assert.match(await txt("#result"), /note 60/);
        await click('[data-note="86"]');
        assert.equal(await txt("#view"), "Steps");
        await click("#stop");
        await page("32 steps");
        await pad(0).click();
        const lit = (n) => p.locator("apc-key-25").evaluate((apc, n) => apc.led(n), n);
        const colour = (n, rgb) =>
          p.waitForFunction(
            ([n, rgb]) => document.querySelector("apc-key-25").led(n)?.color === rgb,
            [n, rgb],
          );
        assert.equal(await p.isChecked("#captions"), false);
        assert.equal(await pad(8).innerText(), "");
        await colour(24, "#FF0000");
        await colour(24, "#FFFF00");
        await p.evaluate(() => (test.energy = 0));
        await shift(24);
        await p.waitForFunction(() => test.energy > 0.1);
        assert.equal(await txt("#play"), "▶ Play");
        await click("#stop");
        await p.evaluate(() => (test.energy = 0));
        await pad(8).hover();
        await p.mouse.down();
        assert.equal((await lit(82)).mode, "solid");
        assert.equal((await lit(83)).mode, "solid");
        assert.equal(await lit(84), null);
        await p.keyboard.press("u");
        assert.equal((await lit(84)).mode, "solid");
        await p.mouse.up();
        await p.waitForFunction(() => test.energy > 0.1);
        await colour(24, "#5400FF");
        await p.keyboard.down("u");
        assert.equal((await lit(24)).color, "#5400FF");
        assert.ok((await lit(28)).brightness < (await lit(24)).brightness);
        await p.keyboard.up("u");
        await p.keyboard.down("q");
        await pad(9).click();
        await pad(10).click();
        await p.keyboard.up("q");
        await colour(25, "#FF0000");
        await colour(26, "#FFFF00");
        await colour(26, "#FF0000");
        await pad(9).click();
        assert.equal(await lit(25), null);
        await page("Steps");
        await pad(32).click();
        await colour(32, "#5400FF");
        await page("Voice");
        await pad(1).click();
        assert.match(await txt("#context"), /Keys → Bass/);
        await click("#stop");
        await p.evaluate(() => (test.energy = 0));
        await p.keyboard.press("t");
        await p.waitForFunction(() => test.energy > 0.1);
        await page("FX");
        assert.match(await txt("#context"), /Keys → Bass/);
        await page("Play");
        assert.match(await txt("#context"), /Keys → Kit/);
        await p.locator("#choices button").nth(3).click();
        await pad(8).tap();
        assert.match(await txt("#result"), /velocity 48/);
        const one = await pad(0).boundingBox(),
          two = await pad(9).boundingBox(),
          finger = (b) => ({ x: b.x + b.width / 2, y: b.y + b.height / 2 });
        const cdp = await p.context().newCDPSession(p);
        for (const touchPoints of [[finger(one)], [finger(one), finger(two)]])
          await cdp.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints });
        await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
        assert.match(await txt("#result"), /velocity 127/);
        await page("Audio");
        await pad(1).click();
        await page("Mixer");
        await pad(1).click();
        assert.match(await txt("#result"), /off/);
        await page("FX");
        await pad(17).click();
        await page("Macros");
        assert.ok(await p.locator("#strip").isHidden());
        const palette = await p
          .locator("apc-key-25")
          .evaluate((d) => Array.from({ length: 8 }, (_, n) => d.led(n).color));
        assert.equal(new Set(palette).size, 1);
        await pad(10).click();
        await pad(2).click();
        await page("Files");
        await pad(0).click();
        await pad(0).click();
        await pad(1).click();
        await pad(39).click();
        assert.match(await txt("#result"), /Saved 1 · AB/);
        await click("#sound");
        assert.equal(await txt("#sound"), "Enable sound");
        assert.ok(await p.evaluate(() => test.stopped > 0));
        await p.reload();
        await p.waitForFunction(() => document.querySelector("#status").textContent.startsWith("Virtual"));
        await page("Files");
        await pad(8).click();
        await pad(8).click();
        assert.match(await txt("#result"), /Loaded AB/);
        await page("32 steps");
        await pad(0).click();
        await colour(24, "#5400FF");
        await colour(24, "#FFFF00");
        await click("#connect");
        for (const [i, name] of ["Keys", "Panel", "Guest", "LED"].entries())
          await p.locator("#ports select").nth(i).selectOption(name);
        await click("#apply");
        assert.equal(await p.evaluate(() => new Set(test.bytes.map(([, n]) => n)).size), 55);
        // Observe actual changing packets on the independent panel output.
        await p.waitForFunction(() =>
          [5, 13, 49].every((c) => test.bytes.some(([s, n, v]) => s === 0x96 && n === 24 && v === c)),
        );
        await p.evaluate(() => {
          const fire = (name, data) => access.inputs.get(name).onmidimessage({ data });
          fire("Panel", [144, 24, 127]);
          fire("Keys", [144, 71, 95]);
          fire("Keys", [128, 71, 0]);
          fire("Panel", [128, 24, 0]);
        });
        assert.ok(await p.evaluate(() => test.bytes.some(([s, n, v]) => s === 0x90 && n === 83 && v === 1)));
        await p.evaluate(() => {
          const fire = (name, data) => access.inputs.get(name).onmidimessage({ data });
          fire("Keys", [144, 71, 100]);
          fire("Keys", [176, 64, 127]);
          fire("Panel", [144, 98, 127]);
          fire("Panel", [144, 86, 127]);
          fire("Panel", [128, 86, 0]);
          fire("Panel", [128, 98, 0]);
        });
        assert.equal(await p.inputValue("#trackMode"), "4");
        await p.evaluate(() => {
          const port = access.inputs.get("Keys");
          port.state = "disconnected";
          access.onstatechange({ port });
        });
        assert.match(await txt("#status"), /disconnected/);
        await p.evaluate(() =>
          window.dispatchEvent(new StorageEvent("storage", { key: "minimidi.sound", newValue: "on" })),
        );
        assert.equal(await txt("#sound"), "Mute sound");
        assert.equal(await p.evaluate(() => test.opened), 0);
        await click("#play");
        await p.waitForFunction(() => test.energy > 3);
        await p.evaluate(() =>
          window.dispatchEvent(new StorageEvent("storage", { key: "minimidi.sound", newValue: "off" })),
        );
        assert.equal(await txt("#sound"), "Enable sound");
        await p.setViewportSize({ width: 390, height: 844 });
        assert.ok(await p.evaluate(() => document.body.scrollWidth <= innerWidth));
        if (!url.startsWith("file")) assert.equal(await p.getAttribute(".brand", "href"), "/minimidi");
        await p.goto(url + "?drums#kit");
        await p.waitForFunction(() => document.querySelector("#status").textContent.startsWith("Virtual"));
        assert.equal(await txt("#view"), "32 steps");
        assert.equal(await p.isChecked("#captions"), false);
        assert.equal(await txt("#play"), "▶ Play");
        assert.equal(await p.evaluate(() => test.opened + test.ports), 0);
        assert.ok(await p.evaluate(() => document.body.scrollWidth <= innerWidth));
        await p.setViewportSize({ width: 1380, height: 950 });
        const hit = finger(await pad(8).boundingBox());
        const b4 = await p.locator('.key[data-index="23"]').boundingBox();
        const note = { x: b4.x + b4.width / 2, y: b4.y + b4.height * 0.8 };
        for (const touchPoints of [[hit], [hit, note]])
          await cdp.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints });
        await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
        await colour(24, "#5400FF");
        await colour(24, "#FFFF00");
        await colour(24, "#FF0000");
        assert.deepEqual(errors, []);
        console.log("PASS", url);
      } catch (e) {
        console.error(errors, await txt("#result"), await txt("#status"));
        throw e;
      } finally {
        await p.close();
      }
    }
  } finally {
    await browser.close();
  }
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
