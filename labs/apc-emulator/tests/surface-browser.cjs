const assert = require("node:assert/strict");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { chromium } = require("playwright");
const file = name => path.resolve(__dirname, "..", name);
const packed = pathToFileURL(file("build/APC-Surfaces.html")).href;
const eq = assert.deepEqual;

// All three MIDI ports are in memory. An accidental early request fails the test.
async function fakePorts(page) {
  await page.addInitScript(() => {
    class Port extends EventTarget {
      constructor(id) { super(); this.name = this.id = id; this.state = "connected"; }
      send(bytes) { window.sent.push([this.id,...bytes]); }
      emit(...data) { this.dispatchEvent(new MessageEvent("midimessage", { data: Uint8Array.from(data) })); }
    }
    const access = new EventTarget();
    access.inputs = new Map(["KEY","PANEL"].map(id => [id, new Port(id)]));
    access.outputs = new Map([["LIGHT",new Port("LIGHT")]]);
    Object.assign(window, { access, sent: [], requests: [] });
    Object.defineProperty(navigator, "requestMIDIAccess", { value: async opts => {
      requests.push(opts);
      return access;
    } });
    // Inspect browser PCM before its simulated output.
    window.peak = 0;
    const copy = AudioBuffer.prototype.copyToChannel;
    AudioBuffer.prototype.copyToChannel = function (data, ...args) {
      window.peak = Math.max(window.peak, ...data);
      return copy.call(this, data, ...args);
    };
  });
}
async function offline(browser) {
  const page = await browser.newPage({ viewport: { width: 1440, height: 960 }, hasTouch: true, offline: true });
  const errors = [], remote = [];
  page.on("pageerror", e => errors.push(e.message));
  page.on("request", r => { if (!r.url().startsWith("file:")) remote.push(r.url()); });
  page.setDefaultTimeout(4500);
  await fakePorts(page);
  await page.goto(packed);
  await page.waitForSelector("#play:enabled");
  await page.check("#labels");
  const device = page.locator("apc-key-25");
  const pad = n => device.locator(".pad[data-note='" + n + "']");
  const scene = n => device.locator(".scene[data-note='" + (82+n) + "']");
  const text = sel => page.locator(sel).innerText();
  const led = n => device.evaluate((d,n) => d.led(n), n);
  eq(await page.evaluate(() => requests), []);
  await pad(35).tap();
  await page.waitForFunction(() => document.querySelector("apc-key-25").led(35).brightness === 100);
  eq((await led(35)).color,"#4CFF88");
  await pad(39).tap();
  await page.waitForFunction(() => document.querySelector("apc-key-25").led(39).mode === "pulse");
  await device.locator(".track[data-note='66']").tap();
  await page.waitForFunction(() => document.querySelector("apc-key-25").led(39).mode === "solid");
  await scene(1).tap();
  await pad(39).tap();
  assert.match(await text("#lead"), /Lead/);
  const cdp = await page.context().newCDPSession(page);
  const point = async (control,id) => {
    const b = await control.boundingBox();
    return { id, x:b.x+b.width/2, y:b.y+b.height*.8 };
  };
  const touch = (type,...touchPoints) => cdp.send("Input.dispatchTouchEvent",{type,touchPoints});
  const q = await point(device.locator(".key[data-index='12']"), 2);
  const step = await point(pad(24),1);
  await touch("touchStart",step,q);
  await touch("touchEnd");
  assert.match(await text("#heading"), /C4/);
  await touch("touchStart",step);
  await page.evaluate(() => window.dispatchEvent(new Event("blur")));
  await touch("touchEnd");
  assert.match(await text("#heading"), /C4/); // focus loss cancels a tap
  await touch("touchStart",step);
  await touch("touchCancel");
  assert.match(await text("#heading"), /C4/);
  await cdp.detach();
  await page.keyboard.down("Shift");
  await scene(1).click();
  await page.keyboard.up("Shift");
  assert.match(await text("#lead"),/Four lanes/);
  await pad(1).click();
  await pad(9).click();
  await page.click("#swap");
  assert.match(await pad(25).innerText(),/A4/);
  await page.click("#sound");
  await page.click("#play");
  await page.waitForFunction(() => peak > .01 && document.querySelector("#position").textContent !== "01.01");
  const max = await page.evaluate(() => peak);
  assert(max < 1);
  await page.click("#rec");
  assert.match(await text("#armed"),/Recording · Lead/);
  await page.keyboard.down("w");
  await page.waitForTimeout(70);
  await page.keyboard.up("w");
  await page.waitForTimeout(40);
  await page.click("#rec");
  await scene(2).click();
  await device.locator(".track[data-note='65']").click();
  await page.waitForFunction(() => document.querySelector("apc-key-25").led(24).color === "#4CFF88");
  await scene(3).click();
  await pad(20).click();
  const kit = page.locator("#values dd").nth(4);
  eq(await kit.innerText(),"50");
  await device.locator(".knob[data-cc='52']").press("ArrowUp");
  eq(await kit.innerText(),"51");
  await scene(4).click();
  await pad(20).click();
  eq((await led(20)).brightness,100);
  await page.click("#panic");
  eq(await text("#panic"),"Resume");
  assert(await page.isDisabled("#play"));
  await page.click("#panic");
  assert(await page.isEnabled("#play"));
  await page.click("#sound");
  await page.uncheck("#labels");
  eq(await pad(20).innerText(),"");
  eq(await page.evaluate(() => requests), []);
  await page.click("#connect");
  await page.click("#list");
  eq(await page.evaluate(() => requests), [{sysex:false}]);
  await page.selectOption("#keybed","KEY");
  await page.selectOption("#panel","KEY");
  await page.selectOption("#feedback","LIGHT");
  await page.click("#attach");
  assert.match(await text("#midi-status"),/different/);
  await page.selectOption("#panel","PANEL");
  await page.click("#attach");
  eq(await page.evaluate(() => sent.length),55);
  assert(await page.evaluate(() => sent.every(m => m[0] === "LIGHT")));
  await page.evaluate(() => {
    access.inputs.get("PANEL").emit(144,83,127);
    access.inputs.get("PANEL").emit(128,83,0);
    access.inputs.get("KEY").emit(144,72,100);
  });
  assert.match(await text("#page"),/STEPS/i);
  // Drop the fake keyboard while the panel still holds a confirmation.
  await page.evaluate(() => {
    const panel = access.inputs.get("PANEL");
    const tap = n => { panel.emit(144,n,127); panel.emit(128,n,0); };
    access.inputs.get("KEY").emit(144,71,100);
    panel.emit(144,98,127);
    tap(71);
    panel.emit(128,98,0);
    tap(32);
    tap(28);
    tap(7);
    panel.emit(144,64,127);
  });
  assert.match(await text("#oled-text"), /SAVE NEW/);
  await page.evaluate(() => {
    access.inputs.get("KEY").state = "disconnected";
    access.dispatchEvent(new Event("statechange"));
    access.inputs.get("PANEL").emit(128,64,0);
    access.inputs.get("PANEL").emit(144,85,127);
  });
  assert.match(await text("#device"),/Port lost/);
  assert.match(await text("#page"),/STEPS/i);
  assert(!await device.evaluate(d => d.inert));
  await page.click("#files");
  assert.match(await text("#save-count"), /^0 SAVED/i);
  assert.match(await text("#oled-text"), /NIGHT 8/);
  eq(errors, []);
  eq(remote, []);
  await page.close();
  console.log("Offline browser OK. Touch, keyboard, step capture, overdub, transport, fake MIDI, peak", max);
}
async function hosted(browser) {
  const page = await browser.newPage({ hasTouch: true, isMobile: true });
  const index = "https://labs.invalid/minimidi", prefix = index + "/apc-emulator/";
  await page.route("**/*", route => {
    const url = route.request().url();
    if (url === index) return route.fulfill({ contentType:"text/html", body:"<title>Labs</title>" });
    assert(url.startsWith(prefix),url);
    return route.fulfill({ path: file("web/" + (url.slice(prefix.length) || "index.html")) });
  });
  for (const method of ["click","Enter"]) {
    if (method === "click") {
      await page.goto(prefix);
      await page.click(".surface-link");
    } else await page.goto(prefix + "surfaces.html");
    await page.waitForSelector("#play:enabled");
    const link = page.getByRole("link",{name:"miniMIDI Labs"});
    if (method === "click") {
      for (const width of [320,390,768,1024,1100,1440]) {
        await page.setViewportSize({width,height:844});
        assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "Overflow " + width);
      }
      await link.locator("svg").click();
    } else await link.press("Enter");
    await page.waitForURL(index);
  }
  await page.close();
  console.log("Hosted stub OK. Prefix, entry, assets, 320–1440 px, Labs return by symbol and keyboard.");
}
(async () => {
  const browser = await chromium.launch({ args: ["--disable-audio-output","--mute-audio","--use-fake-device-for-media-stream"] });
  try { await offline(browser); await hosted(browser); } finally { await browser.close(); }
})().catch(err => { console.error(err); process.exitCode = 1; });
