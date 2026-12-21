// Real page + actual APC component. Silence browser audio and forbid hardware.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { chromium } = require("playwright");
const root = path.resolve(__dirname, "..");
const eq = assert.deepEqual;
const packed = pathToFileURL(path.join(root, "build/APC-Files.html")).href;
const fixture = fs.readFileSync(path.join(root, "web/surfaces/r66.json"));
const live = process.env.APC_LIVE_URL;
async function run(browser, url) {
  const local = url === packed;
  const page = await browser.newPage({
    viewport: { width: 1366, height: 990 },
    hasTouch: true,
    offline: local,
  });
  page.setDefaultTimeout(4500);
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  page.on("response", (response) => {
    if (response.status() >= 400) errors.push(response.url());
  });
  page.on("request", (r) => {
    if (local && !r.url().startsWith("file:")) errors.push(r.url());
  });
  await page.addInitScript(() => {
    window.requests = 0;
    Object.defineProperty(navigator, "requestMIDIAccess", {
      value: () => {
        window.requests++;
        throw Error("offline");
      },
    });
    window.midi = [];
    document.addEventListener(
      "midioutput",
      (e) => window.midi.push([e.detail.portId, ...e.detail.bytes]),
      true
    );
  });
  const device = page.locator("apc-key-25");
  const part = (name, n) => device.locator("." + name + "[data-note='" + n + "']");
  const pad = (n) => part("pad", n),
    track = (i) => part("track", 63 + i);
  const knob = (n) => device.locator(".knob[data-cc='" + (47 + n) + "']");
  const oled = () => page.locator("#oled-text").textContent();
  const mode = async (expected) => {
    if (expected === "closed") assert.ok(await page.locator("#oled").isHidden());
    else {
      assert.ok(await page.locator("#oled").isVisible(), expected);
      eq(await page.locator("#file-panel").getAttribute("data-state"), expected);
    }
  };
  const writes = async (n) =>
    assert.match(await page.locator("#save-count").textContent(), new RegExp("^" + n + " saved"));
  const example = async () => {
    await page.click("#file-example");
    await page.waitForFunction(() =>
      document.querySelector("#oled-text").textContent.includes("JAZZ 90")
    );
  };
  async function point(loc, id) {
    const b = await loc.boundingBox();
    return { id, x: b.x + b.width / 2, y: b.y + 0.72 * b.height };
  }
  if (local) await page.goto(url);
  else {
    await page.goto(url);
    await page.click(".files-link");
    await page.waitForURL("**/surfaces.html#files");
    eq(await page.getByRole("link", { name: "miniMIDI Labs" }).getAttribute("href"), "/minimidi");
  }
  await page.waitForSelector("#oled");
  await mode("edit");
  await page.check("#labels");
  const labels = await device.locator(".pad .caption").allTextContents();
  eq(
    labels,
    ["ABCDE123", "FGHIJ456", "KLMNO789"]
      .flatMap((s) => [...s])
      .concat([..."PQRST", "ESC", "0", "DEL", ..."UVWXYZ", "Space", "OK"])
  );
  assert.ok(
    await page.locator("#oled").evaluate((c) => {
      const pixels = c.getContext("2d").getImageData(0, 0, 128, 64).data;
      return (
        c.width === 128 && c.height === 64 && pixels.filter((n, i) => i % 4 === 3 && n > 0).length > 450
      );
    })
  );
  for (const width of [320, 390, 540, 768, 1024, 1081, 1366]) {
    await page.setViewportSize({ width, height: 990 });
    assert.ok(
      await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
      "overflow " + width
    );
    assert.ok(
      await device.locator(".pad").evaluateAll((pads) =>
        pads.every((b) => {
          const t = b.querySelector(".caption");
          return t.scrollWidth <= b.clientWidth + 1;
        })
      ),
      "pad labels " + width
    );
  }
  await page.click("#files");
  await mode("closed");
  await page.keyboard.down("u"); // piano B4
  await page.keyboard.down("Shift");
  await track(8).click();
  await page.keyboard.up("Shift");
  await mode("browse");
  await pad(32).tap();
  for (const n of [28, 32, 5, 5, 6, 23, 37, 15, 14]) await pad(n).tap();
  assert.match(await oled(), /JAZZ 90/);
  await knob(1).press("ArrowLeft");
  await pad(32).tap();
  assert.match(await oled(), /JAZZ 9A0/);
  await pad(15).tap();
  await knob(8).press("ArrowRight");
  assert.match(await page.locator("#file-live").textContent(), /Main 89/);
  await page.keyboard.up("u");
  eq(await page.evaluate(() => midi.filter((e) => e[0] === 0)), [
    [0, 144, 71, 96],
    [0, 128, 71, 0],
  ]);
  await pad(7).tap();
  await mode("save");
  await writes(0);
  const cdp = await page.context().newCDPSession(page);
  const touch = (type, ...touchPoints) => cdp.send("Input.dispatchTouchEvent", { type, touchPoints });
  await touch("touchStart", await point(track(1), 1));
  await touch("touchCancel");
  await writes(0);
  await track(1).focus();
  await page.keyboard.down("Enter");
  await page.keyboard.press("Tab");
  await page.keyboard.up("Enter");
  await writes(0);
  await track(1).click();
  await mode("browse");
  await writes(1);
  assert.match(await page.locator("#entries .selected").innerText(), /JAZZ 90/);
  await pad(32).click();
  await example();
  if (local)
    await page.screenshot({ path: path.join(root, "build/r66/rehearsal.png"), fullPage: true });
  await page.click("#file-next");
  await mode("replace");
  await track(1).click();
  await writes(1);
  await page.click("#file-cancel");
  await mode("edit");
  assert.match(await oled(), /JAZZ 90/);
  await pad(7).click();
  await track(2).click();
  await writes(2);
  eq(await page.locator("#entries .selected small").textContent(), "v2");
  await pad(39).click();
  await mode("boot");
  await track(3).click();
  eq(await page.locator("#entries .selected b").innerText(), "Boot");
  await page.click("#file-next");
  await pad(28).click();
  await pad(7).click();
  await page.click("#card");
  assert.match(await oled(), /NO CARD/);
  await page.click("#card");
  await page.check("#fail");
  await pad(7).click();
  await track(1).click();
  await mode("edit");
  await writes(2);
  assert.match(await oled(), /SAVE FAILED/);
  await pad(7).click();
  // Blur before the emulator releases its controls. An automatic up must never commit.
  await track(1).hover();
  await page.mouse.down();
  await page.evaluate(() => window.dispatchEvent(new Event("blur")));
  await page.mouse.up();
  await mode("closed");
  await page.evaluate(() => {
    window.midi = [];
  });
  await touch(
    "touchStart",
    await point(device.locator(".key[data-index='23']"), 1),
    await point(device.locator(".sustain"), 2),
    await point(device.locator(".shift"), 3),
    await point(track(8), 4)
  );
  await mode("browse");
  await writes(2);
  await touch("touchEnd");
  eq(
    await page.evaluate(() => midi.filter((e) => e[0] === 0).sort()),
    [
      [0, 144, 71, 96],
      [0, 128, 71, 0],
      [0, 176, 64, 127],
      [0, 176, 64, 0],
    ].sort()
  );
  await pad(32).click();
  await page.click("#file-example");
  await pad(13).click();
  await page.waitForTimeout(360);
  await mode("browse");
  await writes(2);
  const download = page.waitForEvent("download");
  await page.click("#replay");
  assert.ok(fs.readFileSync(await (await download).path()).equals(fixture));
  eq(await page.evaluate(() => requests), 0);
  eq(errors, []);
  await page.close();
  console.log(
    (local ? "Standalone" : "Live lab") +
      " · 320–1366 px, keypad, keyboard, K1/K8, 4 touches, cancel/blur, boot, recovery, exact replay, no hardware requests"
  );
}
(async () => {
  const browser = await chromium.launch({ args: ["--disable-audio-output", "--mute-audio"] });
  try {
    await run(browser, packed);
    if (live) await run(browser, live);
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
