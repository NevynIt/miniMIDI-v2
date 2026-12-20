"use strict";
// Point at the running DSP server or a local preview of the Pages build.
const assert = require("node:assert/strict");
const crypto = require("node:crypto");
const fs = require("node:fs");
const { chromium } = require("playwright");
const root = new URL(process.argv[2] || "http://localhost:8101/");
const home = new URL(process.argv[3] || "/minimidi", root);
const hub = new URL("demos.html", root).href;

async function undertow(page) {
  const wait = condition => page.waitForFunction(condition);
  await wait(() => document.querySelector("#state").textContent === "Preview");
  assert.equal(await page.textContent("#counter"), "28 notes · 0 clips");
  assert.equal(await page.evaluate(() => window.players.length), 0);
  await page.click("#listen");
  await wait(() => players[0].currentTime > .1 && +document.querySelector("#position").value < 96000);
  await page.click("#listen");
  await wait(() => players[0].paused);
  await page.selectOption("#jump", "151451");
  await wait(() => Math.abs(players[0].currentTime * 48000 - 151451) < 2);
  await page.click("#listen");
  await wait(() => +document.querySelector("#position").value > 155000);
  await page.click("#demo");
  assert.equal(await page.evaluate(() => players[0].paused), true);
  assert.match(await page.textContent("#historyTitle"), /5 edits/);
  const [file] = await Promise.all([page.waitForEvent("download"), page.click("#wav")]);
  const hash = crypto.createHash("sha256").update(fs.readFileSync(await file.path())).digest("hex");
  assert.equal(hash, "150d3425f693c809dac446238b7a3710fc3f8ac035dfddf984d914acff1bb525");
  await page.click("#run");
  assert.equal(await page.isDisabled("#listen"), true);
  await page.click("#swap");
  await page.click("#finish");
  assert.equal(await page.isEnabled("#listen"), true);
}

async function check(browser, width) {
  const page = await browser.newPage({viewport:{width, height:865}});
  const errors = [];
  page.setDefaultTimeout(7500);
  page.on("pageerror", e => errors.push(e.message));
  page.on("response", r => { if (r.status() >= 400) errors.push(r.url()) });
  await page.route("**/*", route => {
    const url = route.request().url();
    if (url === home.href) return route.fulfill({body:"Labs index",contentType:"text/html"});
    if (url.startsWith(root.href) || /^(blob|data):/.test(url)) return route.continue();
    errors.push(url);
    return route.abort();
  });
  await page.addInitScript(() => {
    for (const key of ["requestMIDIAccess","mediaDevices","usb","serial"])
      Object.defineProperty(navigator,key,{value:undefined});
    window.AudioContext = window.webkitAudioContext = class {constructor(){throw Error("No sound device")}};
    // Keep a real playback clock without connecting a physical audio output.
    window.players = [];
    const Native = window.Audio;
    window.Audio = function(url) {
      const element = new Native();
      element.muted = true;
      element.volume = 0;
      players.push(element);
      element.src = url;
      return element;
    };
  });
  await page.goto(root.href);
  await page.click('a[href="demos.html"]');
  assert.equal(page.url(), hub);
  const links = await page.locator("main a").evaluateAll(anchors => [...new Set(anchors.map(a => a.href))]);
  const layout = async () => {
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),page.url());
    const logo = page.locator("a").first();
    assert.equal(await logo.evaluate(a => a.href),home.href);
    assert.ok(await logo.locator("svg").count());
  };
  await layout();
  for (const dest of links) {
    await page.goto(dest);
    const url = new URL(dest);
    switch (url.pathname.split("/").pop()) {
      case "studio.html":
        await page.waitForSelector("main:not([inert])");
        if (url.search) assert.equal(await page.inputValue("#example"), url.searchParams.get("patch"));
        break;
      case "tide.html":
        await page.waitForSelector("#preview:visible");
        break;
      case "sampler.html":
        await page.waitForSelector("#bells:enabled");
        break;
      case "undertow.html":
        await undertow(page);
        break;
      case "pool.html":
        await page.waitForSelector("main:not([inert])");
        await page.click("#load");
        assert.match(await page.textContent("#status"),/31 pages free/);
        await page.click("#pack");
        await page.click("#load");
        assert.equal(await page.textContent("#size"),"16");
        break;
      case "native.html":
        await page.waitForSelector("main:not([inert])");
        await page.click("#stage");
        await page.click("#swap");
        await page.waitForSelector('main[data-slot="B"]');
        assert.match(await page.textContent("#live"), /Wire/);
        break;
      case "live-edits.html":
        await page.waitForSelector("main:not([inert])");
        await page.click("#stage");
        await page.click("#activate");
        assert.match(await page.textContent("#feedback"),/288,000/);
        await page.click("#undo");
        assert.match(await page.textContent("#feedback"),/Reverted/);
        break;
      case "comparison.html":
        await page.click('button[value="withLeadVoices"]');
        assert.match(await page.textContent("#voices"),/43/);
        break;
      case "sweep.html":
        await page.click('button[data-run="lossB"]');
        assert.match(await page.textContent("#what"),/missing/);
        break;
      case "streaming.html":
        for (const button of await page.locator(".keys button").all()) await button.click();
        await page.click('button[value="loose4"]');
        assert.equal(await page.textContent("#count"), "1484 / 1500");
        break;
      case "spread.html":
        await page.click("button:has-text('48 split')");
        assert.match(await page.textContent("#bars"),/719 µs/);
        break;
      case "voices.html":
        await page.click('button[data-count="30"]');
        assert.equal(await page.textContent("#peak"),"551 µs");
        break;
    }
    await layout();
    assert.equal(await page.locator('a[href="demos.html"]').count(),1,dest);
    assert.deepEqual(errors, [],dest);
    if (width < 500) await page.locator("a").first().press("Enter");
    else await page.locator("a").first().locator("svg").click();
    await page.waitForURL(home.href);
  }
  await page.close();
  assert.deepEqual(errors,[]);
  console.log(width+"px · "+links.length+" demo links, controls, muted playback, WAV, layout and home passed");
}

(async () => {
  const browser = await chromium.launch({args:["--mute-audio","--disable-audio-output","--disable-background-networking"]});
  try { for (const width of [375,1280]) await check(browser,width) }
  finally {await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
