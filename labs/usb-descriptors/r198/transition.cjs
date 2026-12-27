const { chromium } = require("playwright"),
  assert = require("node:assert/strict"),
  fs = require("fs"),
  os = require("os"),
  path = require("path");
(async () => {
  const browser = await chromium.launch({
    executablePath:
      process.env.CHROMIUM ||
      "/opt/playwright/chromium-1161/chrome-linux/chrome",
    args: ["--mute-audio", "--no-sandbox"],
  });
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), "circuit-r198-"));
  try {
    const p = await browser.newPage({ viewport: { width: 375, height: 812 } });
    await p.addInitScript(() => {
      window.AudioContext = class extends AudioContext {
        constructor() {
          super({ sinkId: { type: "none" } });
        }
      };
    });
    await p.goto(process.argv[2] || "http://127.0.0.1:8111/circuit/");
    await p.click("#free");
    await p.fill("#tempo", "155");
    await p.fill("#pitch", "68");
    await p.selectOption("#pattern", "4");
    await p.click("#grid button");
    await p.click("#chain");
    await p.click("#play");
    assert(
      await p.evaluate(
        () =>
          cur.song.bpm === 155 &&
          cur.song.tracks[0].chain[0] === 4 &&
          pattern().steps[0].notes[0].key === 68,
      ),
    );
    await p.click("#stop");
    fs.mkdirSync(folder + "/Sessions");
    fs.writeFileSync(
      folder + "/Sessions/Demo.ncs",
      Buffer.from(await p.evaluate(() => Array.from(demos.tracks.bytes))),
    );
    fs.writeFileSync(folder + "/Unknown.bin", "Preserve");
    await p.setInputFiles("#folder", folder);
    await p.waitForSelector("optgroup", { state: "attached" });
    await p.click("#agree");
    const [dl] = await Promise.all([
      p.waitForEvent("download"),
      p.click("#save"),
    ]);
    assert.equal(dl.suggestedFilename(), "Pack-copy.zip");
    await p.setInputFiles("#files", {
      name: "bad.zip",
      mimeType: "application/zip",
      buffer: Buffer.from("truncated"),
    });
    await p.waitForTimeout(200);
    assert.match(await p.innerText("#status"), /failed/);
    await p.setInputFiles("#files", "/tmp/minimidi-circuit/Tracks.zip");
    await p.waitForSelector('#project option[value="30"]', {
      state: "attached",
    });
    await p.click("#play");
    await p.waitForTimeout(900);
    const data = await p.evaluate(() => {
      window.second = ahead.src;
      return {
        width: document.documentElement.scrollWidth,
        first: source.buffer.duration,
        next: ahead.t0,
        now: ctx.currentTime,
      };
    });
    console.log(data);
    assert(data.width <= 375);
    await p.waitForTimeout(1000 * (data.next - data.now) + 450);
    assert(
      await p.evaluate(() => source === second && ahead && ctx.currentTime > 0),
    );
    await p.click("#stop");
    assert(await p.evaluate(() => !source && !ahead));
    await p.click("#sound");
    await p.reload();
    assert.equal(await p.innerText("#sound"), "Mute sound");
    assert(await p.evaluate(() => !source));
    console.log(
      "PASS real-time transition, stop, mobile width, sketch, folder, broken ZIP and opt-in restore",
    );
  } finally {
    await browser.close();
    fs.rmSync(folder, { recursive: true });
  }
})();
