import { chromium } from "@playwright/test";
import assert from "node:assert/strict";
const browser = await chromium.launch({
  args: ["--mute-audio", "--no-sandbox"],
  executablePath: process.env.CHROME,
});
try {
  const page = await browser.newPage();
  page.setDefaultTimeout(2500);
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.addInitScript(() => {
    const input = {};
    Object.defineProperty(navigator, "requestMIDIAccess", {
      value: async () => ({ inputs: new Map([[1, input]]) }),
    });
    window.sim = () => input.onmidimessage({ data: [144, 63, 90] });
    window.count = [0, 0];
    for (const [i, key] of ["start", "stop"].entries()) {
      const proto = AudioBufferSourceNode.prototype,
        fn = proto[key];
      proto[key] = function (...args) {
        window.count[i]++;
        return fn.apply(this, args);
      };
    }
  });
  await page.goto(process.argv[2]);
  if (process.argv[2].endsWith("/"))
    await page.getByText("Circuit slices", { exact: true }).click();
  await page.waitForSelector("#play");
  assert(await page.isDisabled("#play"));
  await page.selectOption("#slot", "1");
  await page.check("#reverse");
  await page.click("#sound");
  assert.deepEqual(await page.evaluate(() => window.count), [0, 0]);
  await page.click("#play");
  await page.waitForFunction(() => window.count[0] === 1);
  await page.click("#sound");
  assert.deepEqual(await page.evaluate(() => window.count), [1, 1]);
  assert.equal(
    await page.evaluate(
      async () =>
        (await (await fetch(document.querySelector("#download").href)).blob())
          .size,
    ),
    192044,
  );
  if (process.argv[3]) {
    await page.setInputFiles(
      "#file",
      process.argv[3] + "/Rhythm/PCM/00_test.wav",
    );
    await page.waitForFunction(() =>
      document.querySelector("#message").textContent.startsWith("Loaded"),
    );
    await page.setInputFiles("#folder", process.argv[3] + "/Tracks");
    await page.selectOption("#files", "0");
    await page.waitForFunction(() =>
      document.querySelector("#message").textContent.includes("01_test"),
    );
    await page.setInputFiles("#file", {
      name: "bad.wav",
      mimeType: "audio/wav",
      buffer: Buffer.alloc(10),
    });
    await page.waitForFunction(() =>
      document.querySelector("#message").textContent.startsWith("Expected"),
    );
  }
  await page.click("#sound");
  await page.reload();
  await page.click("#midi");
  await page.evaluate(() => window.sim());
  await page.waitForFunction(() => window.count[0] === 1);
  assert.equal(await page.inputValue("#slice"), "4");
  await page.click("#stop");
  assert.equal(await page.textContent("#status"), "Stopped");
  assert.deepEqual(await page.evaluate(() => window.count), [1, 1]);
  await page.focus("header a");
  await page.keyboard.press("Enter");
  await page.waitForURL("**/minimidi");
  assert.deepEqual(errors, []);
  console.log(
    "Opt-in restored, simulated MIDI slice 4, Stop and keyboard return OK",
    process.argv[3] ? "WAV and Pack folder loaded, malformed WAV refused" : "",
  );
  console.log(
    "Muted Chromium passed silent start, flip, reverse, opt-in, Play, Mute and WAV size",
  );
} finally {
  await browser.close();
}
