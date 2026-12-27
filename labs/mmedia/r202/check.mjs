import { chromium } from "@playwright/test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { createHash } from "node:crypto";
const [url, dir] = process.argv.slice(2);
const browser = await chromium.launch({
  executablePath: process.env.CHROME,
  args: ["--mute-audio"],
});
try {
  const page = await browser.newPage({ viewport: { width: 390, height: 844 } });
  page.setDefaultTimeout(4000);
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.addInitScript(() => {
    window.starts = 0;
    const start = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      window.starts++;
      window.peak = this.buffer
        .getChannelData(0)
        .reduce((a, b) => Math.max(a, Math.abs(b)), 0);
      return start.apply(this, args);
    };
  });
  await page.goto(url);
  if (url.endsWith("/"))
    await page.getByText("Circuit slices", { exact: true }).click();
  const controls = page.locator("#zip,#file,#folder,#files");
  assert.equal(await controls.count(), 4);
  for (const element of await controls.all()) assert(await element.isVisible());
  assert(await page.isDisabled("#play"));
  const requests = [];
  page.on("request", (r) => {
    if (/^https?:/.test(r.url())) requests.push(r.url());
  });
  for (const [model, count, groups] of [
    ["Tracks", 192, 3],
    ["Rhythm", 128, 1],
  ]) {
    const file = dir + "/" + model + ".zip";
    const hash = () =>
      createHash("sha256").update(readFileSync(file)).digest("hex");
    const before = hash();
    await page.setInputFiles("#zip", file);
    await page.waitForFunction(
      () =>
        !document.querySelector("#files").disabled ||
        document.querySelector("#message").textContent.includes("retained"),
    );
    console.log(await page.textContent("#message"));
    assert.equal(await page.locator("#files option").count(), count + 1);
    assert.equal(await page.locator("#files optgroup").count(), groups);
    assert(
      await page.evaluate(
        () => document.documentElement.scrollWidth <= innerWidth,
      ),
    );
    await page.selectOption("#slot", model === "Tracks" ? "0" : "1");
    for (const group of await page.locator("#files optgroup").all()) {
      const option = group.locator("option").last();
      const label = await option.textContent();
      await page.selectOption("#files", await option.getAttribute("value"));
      await page.waitForFunction(
        (n) =>
          document
            .querySelector("#message")
            .textContent.startsWith("Loaded " + n),
        label,
      );
      assert.equal(await page.evaluate(() => window.starts), 0);
      await page.click("#sound");
      await page.click("#play");
      await page.waitForFunction(() => window.peak > 0 && window.starts === 1);
      console.log(
        await group.getAttribute("label"),
        await page.textContent("#message"),
        "peak",
        await page.evaluate(() => window.peak),
      );
      await page.click("#stop");
      await page.click("#sound");
      await page.evaluate(() => (window.starts = 0));
    }
    assert.equal(hash(), before);
  }
  await page.setInputFiles("#zip", {
    name: "broken.zip",
    mimeType: "application/zip",
    buffer: Buffer.alloc(64),
  });
  await page.waitForFunction(() =>
    document.querySelector("#message").textContent.includes("ZIP end missing"),
  );
  assert(await page.isDisabled("#files"));
  assert.deepEqual(requests, []);
  assert.deepEqual(errors, []);
  console.log(
    "PASS mobile controls, original hashes unchanged, silent loads, Play/Stop/Mute, corrupt ZIP refused, no HTTP requests after opening",
  );
} finally {
  await browser.close();
}
