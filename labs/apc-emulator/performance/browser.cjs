const { chromium } = require("playwright"),
  assert = require("node:assert/strict");
const { pathToFileURL } = require("node:url");
const path = require("node:path");
const { execFileSync } = require("node:child_process");
(async () => {
  const secondKick = execFileSync("bash", ["performance/roles.sh", "performance/second-kick.lua"]);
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
        access.inputs.get("Keys").name = "APC Key 25 mk2";
        access.inputs.get("Panel").name = "MIDIIN2 (APC Key 25 mk2)";
        access.outputs.get("LED").name = "MIDIOUT2 (APC Key 25 mk2)";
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
        // R157 follows the applied playhead. Manual beat selection takes effect when stopped.
        const firstBeat = await txt("#title");
        await p.waitForFunction(prev => document.querySelector("#title").textContent !== prev, firstBeat);
        await click("#stop");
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
        assert.equal(await p.isChecked("#captions"), true);
        assert.match(await pad(8).innerText(), /Kick|Hat/);
        await p.uncheck("#captions");
        for (const selector of [
          "aside",
          "#views",
          ".tools",
          "#axis",
          "#strip",
          ".octave",
          ".key .legend",
          ".knob .legend",
        ])
          assert.ok(await p.locator(selector).first().isHidden(), selector);
        assert.equal(await p.locator("apc-key-25 button[title]").count(), 0);
        assert.ok(await p.locator(".shift .legend").isVisible());
        assert.equal(await pad(8).innerText(), "");
        await colour(24, "#FF0000");
        await colour(24, "#FFFF00");
        await p.keyboard.down("q");
        for (const n of [24, 16, 8, 0]) {
          const light = await lit(n);
          assert.equal(light.color, "#FF0000");
          assert.equal(light.mode, "solid");
          assert.equal(light.brightness, 100);
        }
        await p.keyboard.down("w");
        assert.equal((await lit(26)).brightness, 100);
        assert.equal((await lit(16)).brightness, 100);
        await p.keyboard.up("w");
        assert.equal((await lit(26)).brightness, 25);
        await p.keyboard.down("c");
        assert.equal((await lit(16)).mode, "solid");
        await p.keyboard.up("q");
        assert.equal((await lit(16)).mode, "pulse");
        assert.equal((await lit(24)).color, "#FF0000");
        await p.keyboard.up("c");
        assert.equal((await lit(16)).mode, "solid");
        await p.evaluate(() => (test.energy = 0));
        await shift(24);
        await p.waitForFunction(() => test.energy > 0.1);
        await p.check("#captions");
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
        assert.deepEqual(await p.locator("#ports select").evaluateAll((els) => els.map((s) => s.value)), [
          "Keys",
          "Panel",
          "",
          "LED",
        ]);
        assert.equal(await p.evaluate(() => test.bytes.length), 0);
        for (const [i, name] of ["Keys", "Panel", "Guest", "LED"].entries())
          await p.locator("#ports select").nth(i).selectOption(name);
        await click("#apply");
        assert.equal(await txt("#connect"), "APC linked");
        assert.equal(await p.evaluate(() => new Set(test.bytes.map(([, n]) => n)).size), 55);
        // Observe actual changing packets on the independent panel output.
        await p.waitForFunction(() =>
          [5, 13, 49].every((c) => test.bytes.some(([s, n, v]) => s === 0x96 && n === 24 && v === c)),
        );
        await p.evaluate(() => {
          test.bytes.length = 0;
          const send = (data) => access.inputs.get("Keys").onmidimessage({ data });
          send([144, 52, 95]);
          send([144, 60, 99]);
          send([128, 60, 0]);
          send([128, 52, 0]);
        });
        assert.deepEqual(await p.evaluate(() => test.bytes.filter(([, n]) => n === 16)), [
          [0x99, 16, 5],
          [0x96, 16, 5],
          [0x99, 16, 5],
          [0x96, 16, 5],
        ]);
        const hardware = (name, ...packets) =>
          p.evaluate(
            ([name, packets]) => {
              for (const data of packets)
                access.inputs.get(name).onmidimessage({ data: new Uint8Array(data) });
            },
            [name, packets],
          );
        const panel = (n) => hardware("Panel", [144, n, 127], [128, n, 0]);
        const lastPacket = (n) => p.evaluate((n) => test.bytes.filter(([, note]) => note === n).at(-1), n);
        await panel(34); // Third selector, Reed.
        assert.equal(await p.isChecked("#captions"), true);
        assert.match(await pad(8).innerText(), /D4\s+v85/);
        await panel(82);
        assert.equal(await p.inputValue("#brightness"), "1");
        assert.deepEqual(await lastPacket(24), [0x92, 24, 13]);
        assert.deepEqual(await lastPacket(16), [0x94, 16, 13]);
        await p.selectOption("#brightness", "2");
        assert.deepEqual(await lastPacket(24), [0x94, 24, 13]);
        assert.deepEqual(await lastPacket(83), [0x90, 83, 1]);
        await panel(83);
        assert.equal(await p.inputValue("#brightness"), "0");
        await p.uncheck("#captions");
        assert.equal((await lit(34)).color, "#00FF00");
        await hardware("Keys", [144, 62, 99]);
        for (const n of [24, 29, 16, 6]) {
          const pulse = n === 16 || n === 6;
          assert.equal((await lit(n)).color, "#FFFF00");
          assert.equal((await lit(n)).mode, pulse ? "pulse" : "solid");
          assert.deepEqual(await lastPacket(n), [pulse ? 0x99 : 0x96, n, 13]);
        }
        assert.equal((await lit(26)).brightness, 25);
        assert.equal((await lit(34)).color, "#00FF00");
        await click("#focus");
        await p.keyboard.down("r"); // Add F4 from the other keyboard.
        assert.deepEqual(await lastPacket(26), [0x96, 26, 33]);
        await hardware("Keys", [128, 62, 0]);
        assert.deepEqual(await lastPacket(24), [0x91, 24, 13]);
        await p.keyboard.up("r");
        assert.deepEqual(await lastPacket(16), [0x96, 16, 13]);
        await pad(0).click();
        await click("#focus");
        await hardware("Keys", [144, 60, 113], [176, 64, 127]);
        assert.equal(await p.locator(".key[data-index='12'][data-midi],.sustain[data-midi]").count(), 2);
        await p.keyboard.down("q");
        await hardware("Keys", [128, 60, 0], [176, 64, 0]);
        assert.equal(await p.locator("[data-midi]").count(), 0);
        assert.equal((await lit(28)).brightness, 25);
        await p.keyboard.up("q");
        assert.equal((await lit(28)).brightness, 100);
        await p.keyboard.down("q");
        await hardware("Keys", [144, 60, 110]);
        await p.keyboard.up("q");
        assert.equal((await lit(28)).brightness, 25);
        await hardware("Keys", [144, 60, 0]);
        assert.equal((await lit(28)).brightness, 100);
        const before = Number(await p.inputValue("#level"));
        await hardware("Panel", [176, 55, 2]);
        assert.equal(Number(await p.inputValue("#level")), before + 6);
        const k8 = p.locator(".knob[data-cc='55']");
        assert.ok(
          await k8.evaluate((b) => {
            const cap = b.querySelector(".cap");
            return (
              getComputedStyle(cap, "::after").content === "none" &&
              getComputedStyle(cap).transform === "none"
            );
          }),
        );
        await k8.press("ArrowLeft");
        await hardware("Panel", [176, 55, 127]);
        assert.equal(Number(await p.inputValue("#level")), before);
        // The real Shift and a virtual step share one gesture.
        await hardware("Panel", [144, 98, 127]);
        assert.equal(await p.locator(".shift[data-midi]").count(), 1);
        await pad(8).click();
        await hardware("Panel", [128, 98, 0]);
        assert.equal(await txt("#view"), "32 steps");
        await panel(98);
        assert.equal(await txt("#view"), "Pages");
        await panel(35);
        assert.equal(await txt("#view"), "Scenes");
        assert.equal(await p.isChecked("#captions"), false);
        await p.check("#captions");
        assert.equal(await k8.locator(".legend").innerText(), "Main " + before);
        await hardware("Panel", [144, 83, 127]);
        assert.equal(await p.locator(".scene[data-note='83'][data-midi]").count(), 1);
        await hardware("Panel", [128, 83, 0]);
        await p.locator(".pad[data-note='24'][data-led=pulse]").waitFor();
        assert.deepEqual(await lastPacket(24), [0x99, 24, 5]);
        assert.deepEqual(await lastPacket(91), [0x90, 91, 1]);
        await click('[data-note="84"]');
        await p.locator(".pad[data-note='16'][data-led=blink]").waitFor();
        assert.deepEqual(await lastPacket(16), [0x9e, 16, 5]);
        await p.locator(".pad[data-note='16'][data-led=pulse]").waitFor();
        assert.deepEqual(await lastPacket(16), [0x99, 16, 5]);
        await panel(81);
        assert.equal(await txt("#play"), "▶ Play");
        assert.deepEqual(await lastPacket(91), [0x90, 91, 0]);
        await page("Play");
        await panel(82);
        await panel(32);
        assert.deepEqual(await lastPacket(32), [0x96, 32, 8]);
        assert.deepEqual(await lastPacket(33), [0x90, 33, 8]);
        // The softest red pad is bottom left in its block, the hardest top right.
        for (const [n, status, brightness, velocity] of [
          [16, 0x90, 10, 32],
          [17, 0x91, 25, 64],
          [24, 0x92, 50, 96],
          [25, 0x96, 100, 127],
        ]) {
          assert.equal((await lit(n)).brightness, brightness);
          assert.deepEqual(await lastPacket(n), [status, n, 5]);
          await hardware("Panel", [144, n, 127]);
          assert.match(await txt("#result"), new RegExp("velocity " + velocity + "$"));
          assert.deepEqual(await lastPacket(n), [0x96, n, 3]);
          await hardware("Panel", [128, n, 0]);
          assert.deepEqual(await lastPacket(n), [status, n, 5]);
        }
        await panel(85);
        await hardware("Panel", [144, 32, 127]);
        assert.deepEqual(await lastPacket(32), [0x99, 32, 8]);
        await hardware("Panel", [128, 32, 0]);
        assert.deepEqual(await lastPacket(32), [0x96, 32, 8]);
        await page("Scenes");
        await shift(32);
        await page("32 steps");
        assert.ok(
          await p.evaluate(() =>
            test.bytes.every(
              ([s, n]) =>
                (n < 40 && s >= 144 && s <= 159) ||
                (s === 144 && ((n >= 64 && n <= 71) || (n >= 82 && n <= 86) || n === 91 || n === 93)),
            ),
          ),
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
        assert.equal(await p.locator("[data-midi]").count(), 0);
        assert.equal(await txt("#connect"), "Connect MIDI");
        assert.ok(await p.evaluate(() => test.bytes.slice(-55).every(([, , v]) => v === 0)));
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
        const home = url.startsWith("file:")
          ? "https://nevynit.github.io/miniMIDI-v2/"
          : process.env.LIVE_HOME || "/minimidi";
        assert.equal(await p.getAttribute(".brand", "href"), home);
        await p.uncheck("#captions");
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
        await p.check("#captions");
        const configure = async (buffer, message) => {
          await click("#guide");
          await p.locator("#roles").setInputFiles({ name: "kit.roles", mimeType: "text/plain", buffer });
          await p.waitForFunction(
            (s) => document.querySelector("#roleResult").textContent.startsWith(s),
            message,
          );
          await click("#close");
        };
        await click("#play");
        await configure(secondKick, "Stop playback");
        await click("#stop");
        await p.keyboard.down("e");
        assert.equal((await lit(32)).color, "#00FF00");
        await p.keyboard.up("e");
        await configure(secondKick, "Kit roles loaded");
        await configure(Buffer.from("ROLES " + "1".repeat(63) + "8"), "Invalid");
        await click("#focus");
        await p.keyboard.down("e");
        assert.equal((await lit(32)).color, "#FF0000");
        assert.equal((await lit(16)).mode, "pulse");
        await p.keyboard.up("e");
        await p.goto(url + "?melody#notes");
        await p.waitForFunction(() => document.querySelector("#status").textContent.startsWith("Virtual"));
        assert.equal(await txt("#view"), "32 steps");
        assert.match(await txt("#context"), /Keys → Reed/);
        assert.equal(await p.isChecked("#captions"), true);
        await p.uncheck("#captions");
        assert.equal(await pad(8).innerText(), "");
        await p.keyboard.down("w");
        assert.equal((await lit(24)).brightness, 100);
        assert.equal((await lit(16)).mode, "pulse");
        await p.keyboard.up("w");
        assert.equal((await lit(16)).mode, "solid");
        assert.equal(await p.evaluate(() => test.opened + test.ports), 0);
        await p.goto(url + "?lighting#brightness");
        await p.waitForFunction(() => document.querySelector("#status").textContent.startsWith("Virtual"));
        assert.equal(await p.isChecked("#captions"), false);
        assert.equal((await lit(24)).brightness, 50);
        assert.equal((await lit(16)).brightness, 75);
        await click('[data-note="83"]');
        assert.equal((await lit(24)).brightness, 75);
        await p.check("#captions");
        assert.equal(await p.inputValue("#brightness"), "2");
        await p.fill("#strike", "15");
        await click("#focus");
        await p.keyboard.down("q");
        await pad(9).click();
        await p.keyboard.up("q");
        assert.equal((await lit(25)).brightness, 10);
        assert.match(await pad(9).innerText(), /C4\s+v15/);
        await p.fill("#strike", "127");
        await click("#focus");
        await p.keyboard.down("q");
        await pad(11).click();
        await p.keyboard.up("q");
        assert.equal((await lit(27)).brightness, 100);
        assert.match(await pad(11).innerText(), /C4\s+v127/);
        await p.selectOption("#brightness", "1");
        assert.equal((await lit(25)).brightness, 50);
        assert.equal((await lit(27)).brightness, 50);
        await p.selectOption("#brightness", "0");
        assert.equal((await lit(25)).brightness, 100);
        assert.match(await pad(9).innerText(), /C4\s+v15/);
        await p.goto(url + "?contrast#pads");
        await p.waitForFunction(() => document.querySelector("#status").textContent.startsWith("Virtual"));
        assert.equal(await txt("#view"), "Play");
        assert.equal(await txt("#play"), "▶ Play");
        assert.equal(await p.evaluate(() => test.opened + test.ports), 0);
        for (const base of [16, 18, 20, 22, 0, 2, 4, 6]) {
          const block = await Promise.all([0, 1, 8, 9].map((x) => lit(base + x)));
          assert.deepEqual(block.map((led) => led.brightness), [10, 25, 50, 100]);
          assert.equal(new Set(block.map((led) => led.color)).size, 1);
        }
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
