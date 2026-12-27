const { chromium } = require("playwright"),
  assert = require("node:assert/strict"),
  fs = require("fs");
const url = process.argv[2] || "http://127.0.0.1:8111/circuit/";
(async () => {
  const browser = await chromium.launch({
    executablePath:
      process.env.CHROMIUM ||
      "/opt/playwright/chromium-1161/chrome-linux/chrome",
    args: ["--mute-audio", "--no-sandbox"],
  });
  try {
    const p = await browser.newPage(),
      errors = [],
      requests = [];
    p.on("pageerror", (e) => errors.push(e.message));
    p.on("request", (req) => {
      if (!req.isNavigationRequest() && req.url().startsWith("http"))
        requests.push(req.url());
    });
    p.setDefaultTimeout(10000);
    async function wait(fn) {
      for (let i = 0; i < 4000; i++) {
        if (await p.evaluate(fn)) return;
        await p.waitForTimeout(45);
      }
      throw Error("timeout " + fn);
    }
    await p.addInitScript(() => {
      window.AudioContext = class extends AudioContext {
        constructor() {
          super({ sinkId: { type: "none" } });
        }
      };
      window.calls = 0;
      Object.defineProperty(navigator, "requestMIDIAccess", {
        value: async ({ sysex }) => {
          if (sysex) throw Error("sysex");
          calls++;
          return {
            inputs: new Map([
              ["fake", { id: "fake", name: "Test", state: "connected" }],
            ]),
          };
        },
      });
    });
    const click = (s) => p.click("#" + s),
      get = (s) => p.innerText("#" + s);
    async function download(id, verify) {
      const [d] = await Promise.all([p.waitForEvent("download"), click(id)]);
      if (verify)
        require("node:child_process").execFileSync(
          "python3",
          ["r198/verify_copy.py", verify, await d.path()],
          { stdio: "inherit" },
        );
      return fs.readFileSync(await d.path());
    }
    await p.goto(url);
    assert.equal(await p.getAttribute("header a", "href"), "/minimidi");
    assert.equal(await get("sound"), "Enable sound");
    for (const id of ["tracks", "rhythm", "free"]) {
      await click(id);
      await click("play");
      assert(
        await p.evaluate(
          () =>
            source.buffer.getChannelData(0).some((x) => x) &&
            gain.gain.value === 0,
        ),
      );
      await click("sound");
      assert(await p.evaluate(() => gain.gain.value > 0));
      await click("sound");
      await click("stop");
    }
    for (const type of ["Tracks", "Rhythm"]) {
      await click(type.toLowerCase());
      await p.fill("#vel", "43");
      await click("apply");
      await click("agree");
      const native = await download("save"),
        mmp = await download("send");
      console.log(type, await get("diff"));
      await p.goto(url + "exchange.html");
      await p.setInputFiles("#file", {
        name: "copy.mmp",
        mimeType: "application/octet-stream",
        buffer: mmp,
      });
      await p.waitForSelector('#choice option:has-text("copy.mmp")', {
        state: "attached",
      });
      await p.selectOption("#to", type);
      await click("accept");
      assert((await download("save")).equals(native));
      await p.goto(url);
      await p.setInputFiles("#files", {
        name: "copy.ncs",
        mimeType: "application/octet-stream",
        buffer: native,
      });
      await wait(() => queue.length === 1);
      await click("agree");
      assert((await download("save")).equals(native));
    }
    await p.setInputFiles("#files", {
      name: "bad.ncs",
      mimeType: "application/octet-stream",
      buffer: Buffer.alloc(10),
    });
    await wait(() => $("status").textContent.includes("failed"));
    await p.setInputFiles(
      "#files",
      ["Tracks", "Rhythm"].map((n) => "/tmp/minimidi-circuit/" + n + ".zip"),
    );
    await wait(() => queue.length === 47);
    assert.deepEqual(
      await p
        .locator("optgroup")
        .evaluateAll((gs) => gs.map((g) => g.children.length)),
      [16, 7, 8, 16],
    );
    await click("all");
    for (let i = 0; i < 47; i++) {
      if (i) await click("next");
      await wait(() => +$("position").value > 0);
      const info = await p.evaluate(() => ({
        idx,
        name: cur.name,
        peak: source.buffer
          .getChannelData(0)
          .reduce((a, v) => Math.max(a, Math.abs(v)), 0),
        pos: +$("position").value,
        compare: $("compare").textContent,
      }));
      assert.equal(info.idx, i);
      assert(info.peak > 0);
      if (i < 31) assert(info.compare.includes("64/64"));
      console.log(JSON.stringify(info));
    }
    await click("prev");
    await click("stop");
    assert(await p.evaluate(() => idx === 45 && !source));
    const returns = [];
    for (const [i, expected] of [
      [16, 747],
      [31, 743],
    ]) {
      await p.selectOption("#project", String(i));
      await p.fill("#vel", "43");
      await click("apply");
      await click("agree");
      console.log(await get("diff"));
      assert(
        await p.evaluate(
          (o) => cur.bytes[o] === 43 && cur.original[o] !== 43,
          expected,
        ),
      );
      const zip = await download("save", i === 16 ? "Tracks" : "Rhythm");
      returns.push({
        native: Buffer.from(await p.evaluate(() => Array.from(cur.bytes))),
        mmp: await download("send"),
        type: i === 16 ? "Tracks" : "Rhythm",
      });
      console.log("verified copy", zip.length);
    }
    // Accelerate only the end notifications, keep actual Web Audio buffers.
    await p.evaluate(() => {
      window.played = 0;
      const original = AudioBufferSourceNode.prototype.start;
      AudioBufferSourceNode.prototype.start = function () {
        played++;
        original.call(this, 0, 0, 0.001);
      };
    });
    await click("all");
    await wait(() => $("status").textContent === "Queue complete", null, {
      timeout: 180000,
    });
    const stats = await p.evaluate(() => ({
      played,
      clock: clock.memory.buffer.byteLength,
      voice: voice.memory.buffer.byteLength,
      heap: performance.memory.usedJSHeapSize,
    }));
    console.log(stats);
    assert.equal(stats.played, 445);
    for (const { native, mmp, type } of returns) {
      await p.goto(url + "exchange.html");
      await p.setInputFiles("#file", {
        name: "copy.mmp",
        mimeType: "application/octet-stream",
        buffer: mmp,
      });
      await p.waitForSelector('#choice option:has-text("copy.mmp")', {
        state: "attached",
      });
      await p.selectOption("#to", type);
      await click("accept");
      assert((await download("save")).equals(native));
      console.log(type, "Pack phrase return byte exact");
    }
    await p.goto(url);
    await click("sound");
    await p.goto(url + "controller.html");
    assert.equal(await get("sound"), "Mute sound");
    assert.equal(await p.evaluate(() => calls), 0);
    await click("play");
    await click("up");
    await click("stop");
    await click("permit");
    await p.selectOption("#device", "fake");
    assert.match(await get("midiState"), /Listening to Test/);
    await click("stop");
    await click("sound");
    assert.deepEqual(errors, []);
    assert.deepEqual(requests, []);
    console.log("PASS");
  } finally {
    await browser.close();
  }
})();
