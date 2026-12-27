import { chromium } from "@playwright/test";
import assert from "node:assert/strict";
const browser = await chromium.launch({
  executablePath: process.env.CHROME,
  args: ["--mute-audio"],
});
try {
  const page = await browser.newPage({ viewport: { width: 390, height: 844 } });
  page.setDefaultTimeout(3000);
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.goto(process.argv[2]);
  if (process.argv[2].endsWith("/"))
    await page.getByText("Program selection", { exact: true }).click();
  const text = (id) => page.textContent("#" + id);
  async function click(id, expected, active = "Wood SF2") {
    await page.click("#" + id);
    assert((await text("result")).includes(expected));
    assert.equal(await text("active"), active);
    console.log(await text("result"), active);
  }
  assert.equal(await text("candidate"), "Wood loose DS");
  await click("commit", "Waiting");
  await click("missing", "Missing");
  await click("choose", "OK");
  await click("wrong", "Content changed");
  await click("choose", "OK");
  await click("remount", "OK");
  await click("late", "Stale");
  await page.selectOption("#items", "4");
  await click("choose", "OK");
  await click("load", "OK");
  await click("commit", "OK", "Pulse direct");
  assert.match(await text("live"), /module 2/);
  await page.locator("#seek").fill("25");
  assert.match(await text("step"), /25 \/ 25 · matched/);
  assert.equal(await text("active"), "None");
  assert(
    await page.evaluate(
      () => document.documentElement.scrollWidth <= innerWidth,
    ),
  );
  await page.focus("a");
  await page.keyboard.press("Enter");
  await page.waitForURL("**/minimidi");
  assert.deepEqual(errors, []);
  console.log("PASS 25 golden steps, mobile controls and keyboard Labs return");
} finally {
  await browser.close();
}
