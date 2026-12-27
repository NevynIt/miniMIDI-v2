import { chromium } from "@playwright/test";
import assert from "node:assert/strict";
const browser = await chromium.launch({
  executablePath: process.env.CHROME,
  args: ["--mute-audio"],
});
try {
  const page = await browser.newPage({ viewport: { width: 390, height: 844 } });
  page.setDefaultTimeout(2200);
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.addInitScript(() => {
    window.starts = window.stops = 0;
    for (const op of ["start", "stop"]) {
      const fn = AudioBufferSourceNode.prototype[op];
      AudioBufferSourceNode.prototype[op] = function (...args) {
        window[op + "s"]++;
        if (op === "start")
          window.peak =
            this.buffer
              .getChannelData(0)
              .reduce((a, b) => Math.max(a, Math.abs(b)), 0) * 32768;
        return fn.apply(this, args);
      };
    }
  });
  await page.goto(process.argv[2]);
  if (process.argv[2].endsWith("/"))
    await page.getByText("Audition library", { exact: true }).click();
  const click = (id) => page.click("#" + id);
  const read = (id) => page.textContent("#" + id);
  await click("preview");
  assert.equal(await page.evaluate(() => window.starts), 0);
  assert.match(await read("message"), /4334 · muted/);
  await click("sound");
  await click("preview");
  await page.waitForFunction(() => window.peak === 4334);
  await click("sound");
  assert.equal(await page.evaluate(() => window.stops), 1);
  await click("apply");
  assert.equal(await read("active"), "Wood SF2");
  await click("next");
  await page.locator("#items button").first().click();
  await click("prepare");
  await click("preview");
  assert.match(await read("message"), /unavailable/);
  await click("cancel");
  assert.equal(await read("candidate"), "None");
  await page.fill("#query", "xx");
  assert.equal(await read("page"), "No matches");
  await page.fill("#query", "LoOsE");
  await page.locator("#items button").click();
  await click("missing");
  assert.match(await read("message"), /Missing/);
  assert.equal(await read("active"), "Wood SF2");
  await page.locator("#items button").click();
  await click("prepare");
  await click("apply");
  assert.equal(await read("active"), "Wood loose DS");
  assert.equal(await read("revision"), "Revision 2");
  await click("sound");
  await click("listen");
  await page.waitForFunction(() => window.starts === 2);
  await click("stop");
  await page.click("summary");
  await page.locator("#seek").fill("30");
  assert.match(await read("count"), /30 matched/);
  assert(
    await page.evaluate(
      () => document.documentElement.scrollWidth <= innerWidth,
    ),
  );
  await page.reload();
  assert.equal(await read("sound"), "Mute sound");
  assert.equal(await page.evaluate(() => window.starts), 0);
  await page.focus("header a");
  await page.keyboard.press("Enter");
  await page.waitForURL("**/minimidi");
  assert.deepEqual(errors, []);
  console.log(
    "PASS muted mobile: opt-in 4334 peak, mute, page 2 module refused, cancel, empty and mixed-case searches, missing preserved SF2, DS revision 2, applied playback, stop, 30-step replay, preference restored silent, keyboard Labs return",
  );
} finally {
  await browser.close();
}
