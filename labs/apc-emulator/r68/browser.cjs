// Play the rendered controller. Simulate all MIDI edges, disable audio output.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { chromium } = require("playwright");
const root = path.resolve(__dirname, "..");
const packed = pathToFileURL(path.join(root, "build/APC-Chooser.html")).href;
const fixture = fs.readFileSync(path.join(root, "web/map/replay.json"));
const live = process.env.APC_LIVE_URL;
const eq = assert.deepEqual;
const shot = (name) => path.join(root, "build/r68/" + name + ".png");

async function exercise(browser, url) {
  const local = url === packed;
  const p = await browser.newPage({
    viewport: { width: 1366, height: 1050 },
    hasTouch: true,
    offline: local,
  });
  p.setDefaultTimeout(4000);
  const errors = [];
  p.on("pageerror", (e) => errors.push(e.message));
  p.on("response", (response) => {
    if (response.status() >= 400) errors.push(response.url());
  });
  p.on("request", (r) => {
    if (local && !r.url().startsWith("file:")) errors.push(r.url().slice(0, 100));
  });
  await p.addInitScript(() => {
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
    window.peak = 0;
    const copy = AudioBuffer.prototype.copyToChannel;
    AudioBuffer.prototype.copyToChannel = function (data, ...args) {
      window.peak = Math.max(peak, ...data);
      return copy.call(this, data, ...args);
    };
  });
  const device = p.locator("apc-key-25");
  const part = (type, n) => device.locator("." + type + "[data-note='" + n + "']");
  const pad = (n) => part("pad", n),
    track = (i) => part("track", 63 + i);
  const touch = await p.context().newCDPSession(p);
  const contacts = (type, ...touchPoints) =>
    touch.send("Input.dispatchTouchEvent", { type, touchPoints });
  async function point(loc, id) {
    const b = await loc.boundingBox();
    return { id, x: b.x + b.width / 2, y: b.y + 0.66 * b.height };
  }
  const state = async (index, open = false) => {
    eq(await p.locator("#page").getAttribute("data-index"), String(index));
    eq(await p.locator("#page").getAttribute("data-choosing"), open ? "1" : "0");
  };
  const msg = (sel) => p.locator(sel).textContent();
  async function shifted(button) {
    await p.keyboard.down("Shift");
    await button.click();
    await p.keyboard.up("Shift");
  }
  const switchPad = async (n) => {
    await p.click("#open");
    await pad(n).click();
  };
  await p.goto(url);
  if (!local) {
    await p.click(".chooser-link");
    await p.waitForURL("**/map.html?build=r68-2");
    eq(await p.getByRole("link", { name: "miniMIDI Labs" }).getAttribute("href"), "/minimidi");
  }
  await p.waitForSelector("apc-key-25");
  await state(6);
  await p.check("#labels");
  eq(await device.locator(".scene:not(.stop) .legend").allTextContents(), [
    "Clip Stop",
    "Solo",
    "Mute",
    "Rec Arm",
    "Select",
  ]);
  eq(await device.locator(".track .legend").allTextContents(), [
    "▲",
    "▼",
    "◀",
    "▶",
    "Volume",
    "Pan",
    "Send",
    "Device",
  ]);
  for (const width of [320, 390, 540, 768, 900, 1100, 1111, 1366]) {
    await p.setViewportSize({ width, height: 1050 });
    assert.ok(
      await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
      "overflow " + width
    );
    assert.ok(
      await device
        .locator(".pad")
        .evaluateAll((cells) =>
          cells.every((b) => b.querySelector(".caption").scrollWidth <= b.clientWidth + 1)
        ),
      "label " + width
    );
  }
  if (local) await p.screenshot({ path: shot("drums"), fullPage: true });
  await p.click("#sound");
  await pad(25).click();
  assert.match(await msg("#status"), /Kick · 127/);
  await p.waitForFunction(() => peak > 0);
  await p.click("#sound");
  await p.keyboard.down("u");
  await shifted(part("scene", 86));
  await state(6, true);
  await p.waitForFunction(() => document.querySelector("#key-state").textContent.includes("1 held"));
  if (!local) await p.screenshot({ path: shot("chooser"), fullPage: true });
  await pad(35).hover();
  await p.mouse.down();
  assert.match(await msg("#page"), /Patterns/);
  await state(6, true);
  await p.mouse.up();
  await state(3);
  await p.keyboard.up("u");
  eq(await p.evaluate(() => midi.filter((e) => e[0] === 0)), [
    [0, 144, 71, 96],
    [0, 128, 71, 0],
  ]);
  await shifted(track(3));
  await state(6);
  await p.click("#cross");
  await shifted(device.locator(".sustain"));
  await state(6, true);
  const chord = await p.locator("#edges li").allTextContents();
  assert.ok(chord.slice(0, 4).every((row) => row.includes("Input")));
  assert.match(chord[3], /1 PanelShift ↓90 62 7F/);
  assert.match(chord[2], /0 KeysSustain ↓B0 40 7F/);
  await pad(38).tap();
  await state(6);
  // A held musical pedal must survive changing the shortcut to B.
  await p.click("#sustain");
  await p.waitForFunction(() => document.querySelector("#key-state").textContent.includes("Sustaining"));
  assert.match(await p.locator("#edges li").first().textContent(), /Music0 KeysSustain ↓/);
  await p.keyboard.press("u");
  await p.click("#open");
  await state(6);
  await p.click("#panel");
  await p.click("#open");
  await state(6, true);
  await pad(32).click();
  await state(0);
  await p.waitForFunction(() => document.querySelector("#key-state").textContent.includes("1 held"));
  await p.click("#sustain");
  await p.waitForFunction(() => document.querySelector("#key-state").textContent.includes("0 held"));
  await p.click("#cross");
  await contacts(
    "touchStart",
    await point(device.locator(".key[data-index='23']"), 1),
    await point(device.locator(".shift"), 2),
    await point(device.locator(".sustain"), 3)
  );
  await state(0, true);
  await contacts("touchEnd");
  await contacts("touchStart", await point(pad(35), 1));
  await contacts("touchCancel");
  await state(0, true);
  await pad(35).tap();
  await state(3);
  await p.click("#other");
  await p.click("#open");
  await p.uncheck("#cable1");
  await state(3);
  await p.waitForFunction(() => document.querySelector("#guest-state").textContent.includes("1 held"));
  await p.check("#cable1");
  await p.uncheck("#other");
  await p.click("#open");
  await p.uncheck("#cable0");
  await state(3);
  await p.check("#cable0");
  await p.click("#panel");
  await switchPad(39);
  await state(7);
  for (const n of [32, 28, 32, 5, 5, 6, 23, 37, 15, 14, 7]) await pad(n).click();
  assert.match(await msg("#oled-text"), /SAVE NEW.*JAZZ 90/);
  await track(1).focus();
  await p.keyboard.down("Enter");
  await p.keyboard.press("Tab");
  await p.keyboard.up("Enter");
  eq(await msg("#bank"), "0 saved");
  await track(1).click();
  eq(await msg("#bank"), "1 saved");
  await pad(13).click();
  await state(3);
  await p.click("#open");
  await pad(32).hover();
  await p.mouse.down();
  await p.evaluate(() => window.dispatchEvent(new Event("blur")));
  await p.mouse.up();
  await state(3);
  await p.click("#display");
  await p.click("#labels");
  assert.ok(await p.locator("#monitor").isHidden());
  await p.click("#probes");
  await p.click("#open");
  eq(await device.locator(".pad[data-led]").count(), 40);
  eq(await pad(32).locator(".caption").textContent(), "");
  await pad(7).click();
  await state(39);
  await p.click("#probes");
  await state(6);
  await p.click("#display");
  await p.click("#labels");
  await part("scene", 84).click();
  await track(3).click();
  assert.match(await msg("#status"), /Mute/);
  await p.click("#rec");
  await p.click("#play");
  assert.match(await msg("#rec"), /End take/);
  await p.click("#stop");
  await p.click("#panic");
  await p.click("#panic");
  await p.click("#guide");
  if (local) {
    await p.emulateMedia({ media: "print" });
    await p.setViewportSize({ width: 695, height: 1024 });
    const pdf = await p.pdf({
      path: path.join(root, "build/r68/APC-control-map.pdf"),
      preferCSSPageSize: true,
      printBackground: true,
    });
    eq(pdf.toString("latin1").match(/\/Type\s*\/Page\b/g).length, 1);
    await p.screenshot({ path: shot("print"), fullPage: true });
    await p.emulateMedia({ media: "screen" });
  }
  await p.locator("#card button").last().click();
  const download = p.waitForEvent("download");
  await p.click("#replay");
  assert.ok(fs.readFileSync(await (await download).path()).equals(fixture));
  eq(await p.evaluate(() => requests), 0);
  eq(errors, []);
  console.log(
    (local ? "Standalone" : "Live lab") +
      " · A/B, held B4, 3 touches, 40 lamps, cancellation, guest, cable loss, Files, record, 320–1366 px, exact replay, no hardware requests. Silent PCM peak " +
      (await p.evaluate(() => peak)).toFixed(4)
  );
  await p.close();
}

async function prefix(browser) {
  const p = await browser.newPage({ viewport: { width: 390, height: 880 }, hasTouch: true });
  p.setDefaultTimeout(4000);
  const index = "https://labs.invalid/minimidi",
    prefix = index + "/apc-emulator/";
  // A browser that previously opened Files may have a fresh cached engine
  // at the old URL. Model its missing R68 export without checking in WASM.
  const legacy = fs.readFileSync(path.join(root, "web/surfaces/stock.js"), "utf8") + `
    const oldFactory = createSurfaceEngine;
    createSurfaceEngine = async () => {
      const m = await oldFactory();
      delete m._mapHit;
      return m;
    };
  `;
  await p.route("**/*", (route) => {
    const url = route.request().url();
    if (url === index) return route.fulfill({ contentType: "text/html", body: "<title>Labs</title>" });
    assert.ok(url.startsWith(prefix), url);
    if (new URL(url).pathname.endsWith("/surfaces/stock.js"))
      return route.fulfill({ contentType: "text/javascript", body: legacy });
    return route.fulfill({ path: path.join(root, "web", url.slice(prefix.length) || "index.html") });
  });
  for (const method of ["tap", "Enter"]) {
    await p.goto(prefix + "map.html");
    await p.waitForFunction(() => document.querySelector("#status").textContent !== "Ready");
    eq(await p.locator("#status").textContent(), "Ready · Drums");
    await p.waitForSelector("apc-key-25");
    await p.locator("#open").tap();
    await p.locator("apc-key-25 .pad[data-note='32']").tap();
    eq(await p.locator("#page").innerText(), "Patchbay");
    const link = p.getByRole("link", { name: "miniMIDI Labs" });
    if (method === "tap") await link.locator("svg").tap();
    else await link.press("Enter");
    await p.waitForURL(index);
  }
  await p.close();
  console.log("Hosted prefix · stale Files engine, mobile chooser, Labs return by symbol and Enter");
}
(async () => {
  const browser = await chromium.launch({ args: ["--disable-audio-output", "--mute-audio"] });
  try {
    await exercise(browser, packed);
    await prefix(browser);
    if (live) await exercise(browser, live);
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
