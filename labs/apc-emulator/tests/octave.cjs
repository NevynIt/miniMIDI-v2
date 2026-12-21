const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
(async () => {
  const browser = await chromium.launch({ args: ["--mute-audio", "--disable-audio-input"] });
  try {
    const page = await browser.newPage({ reducedMotion: "no-preference" });
    await page.goto(pathToFileURL(path.resolve("web/pair.html")).href);
    const result = await page.evaluate(() => {
      let [a, b] = document.querySelectorAll("apc-key-25"),
        messages = 0;
      a.addEventListener("midioutput", () => messages++);
      const states = [];
      function read(d) {
        return [".down", ".up"].map((k) => {
          const lamp = d.shadowRoot.querySelector(k + " .oct-lamp"),
            anim = lamp.getAnimations()[0];
          const level = () => +getComputedStyle(lamp).opacity;
          if (!anim) return [0, level()];
          const count = anim.effect.getTiming().iterations;
          anim.pause();
          const seen = [];
          for (let i = 0; i < count; i++) {
            anim.currentTime = i * 360 + 40;
            seen.push(level());
            anim.currentTime = i * 360 + 240;
            seen.push(level());
          }
          anim.finish();
          return [count, level(), seen.join("")];
        });
      }
      states.push(read(a));
      for (const key of [
        "up",
        "up",
        "up",
        "down",
        "down",
        "down",
        "down",
        "down",
        "down",
        "up",
        "up",
        "up",
      ]) {
        a.shadowRoot.querySelector("." + key).click();
        a.clearLeds();
        states.push(read(a));
      }
      const quick = ["up", "up", "up", "down", "down", "down"];
      for (const key of quick) a.shadowRoot.querySelector("." + key).click();
      const active = a.shadowRoot.querySelectorAll(".oct-lamp");
      return {
        states,
        other: read(b),
        messages,
        animations: [...active].map((l) => l.getAnimations().length),
      };
    });
    const off = [0, 0],
      on = [0, 1],
      zero = [1, 0, "01"],
      pulse = (n) => [n, 1, "01".repeat(n)];
    const up = [
      [off, on],
      [off, pulse(2)],
      [off, pulse(3)],
      [off, pulse(2)],
      [off, pulse(1)],
      [zero, zero],
    ];
    assert.deepEqual(result.states, [[off, off], ...up, ...up.map(([a, b]) => [b, a])]);
    assert.equal(result.messages, 0);
    assert.deepEqual(result.other, [off, off]);
    assert.deepEqual(result.animations, [1, 1]);
    await page.waitForTimeout(430);
    assert.deepEqual(
      await page
        .locator("apc-key-25")
        .first()
        .locator(".oct-lamp")
        .evaluateAll((nodes) => nodes.map((el) => getComputedStyle(el).opacity)),
      ["0", "0"],
    );
    console.log("PASS octave LEDs ±1..3 and back, centre, rapid reversal, independent instances, no MIDI");
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
