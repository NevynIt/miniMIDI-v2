import { chromium } from "@playwright/test";
import assert from "node:assert/strict";
const [url, dir] = process.argv.slice(2);
const browser = await chromium.launch({
  executablePath: process.env.CHROME,
  args: ["--mute-audio"],
});
try {
  const page = await browser.newPage({ viewport: { width: 390, height: 844 } });
  page.setDefaultTimeout(2500);
  page.on("pageerror", (e) => console.error(e));
  await page.goto(url);
  if (url.endsWith("/"))
    await page.getByText("Media inspector", { exact: true }).click();
  assert.match(await page.textContent("#result"), /5 events/);
  await page.locator("#position").fill("4");
  assert.match(await page.textContent("#detail"), /frame 48000/);
  await page.selectOption("#rate", "44100");
  await page.locator("#position").fill("4");
  assert.match(await page.textContent("#detail"), /frame 44100/);
  await page.click("#wave");
  assert.match(await page.textContent("#detail"), /-8000/);
  await page.click("#bad");
  assert.match(await page.textContent("#result"), /malformed/);
  assert.equal(await page.locator("#cases option").count(), 17);
  for (const name of ["Loose DS", "Missing WAV", "One event over"]) {
    await page.selectOption("#cases", { label: name });
    console.log(
      await page.textContent("#decision"),
      await page.textContent("#metrics"),
    );
  }
  await page.setInputFiles("#file", dir + "/score.mid");
  await page.waitForFunction(() =>
    document.querySelector("#result").textContent.startsWith("5 events"),
  );
  await page.focus("a");
  await page.keyboard.press("Enter");
  await page.waitForURL("**/minimidi");
  console.log(
    "PASS muted mobile · 48 and 44.1 kHz timing, PCM24, malformed MIDI, trace selection, local import and Labs return",
  );
} finally {
  await browser.close();
}
