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

async function capacity(page) {
  await page.waitForSelector('main[data-phase="ready"]');
  const click = id => page.click('[data-codec="' + id + '"]');
  const active = () => page.locator('.tile.live').allTextContents();
  const status = () => page.textContent('#feedback');
  // The quiet window is deliberately brief. Sample it on animation frames.
  const phase = s => page.waitForFunction(value => document.querySelector("main").dataset.phase === value,s);
  assert.equal(await page.locator('[data-codec]').count(),16);
  const before = await active();
  assert.equal(before.length,5);
  await click(16);
  assert.match(await status(),/Full/);
  assert.deepEqual(await active(),before);
  await click(1);
  await phase("quiet");
  assert.deepEqual(await active(),before.slice(1));
  await phase("ready");
  assert.match(await status(),/96 frames quiet .*2 ms/);
  assert.deepEqual(await active(),before.slice(1).concat("A16Pair 1"));
  await page.check("#fail");
  await click(6);
  await click(2);
  await phase("held");
  assert.match(await status(),/Release unconfirmed/);
  assert.ok(await page.isDisabled('[data-codec="6"]'));
  await page.click('#reset');
  await page.selectOption('#guard','0');
  assert.equal((await active()).length,8);
  await page.selectOption('#population','8');
  await page.selectOption('#guard','32');
  await page.selectOption('#layout','3');
  assert.equal((await active()).length,4);
  assert.equal(await page.locator('.tile.worker').count(),6);
  await page.selectOption("#setup","4");
  await click(8);
  await click(3);
  await phase("ready");
  assert.match(await status(),/288 frames quiet .*6 ms/);
  await click(8);
  await phase("ready");
  assert.equal((await active()).length,3);
  await click(7);
  assert.ok((await active()).includes('A07Pair 3'));
  await page.selectOption('#guard','16');
  await page.selectOption('#population','16');
  for (const [mode,count] of [[0,16],[1,12],[2,8],[3,6],[4,3]]) {
    await page.selectOption('#layout',String(mode));
    assert.equal(await page.locator('.tile.worker').count(),count);
  }
  for (let n=1;n<=5;n++) {
    await page.selectOption('#population',String(n));
    assert.equal(await page.locator('.tile.worker').count(),Math.min(n,3));
    assert.equal(await page.locator('.tile').count(),n);
  }
  await page.selectOption('#layout','3');
  assert.match(await page.textContent('#headroom'),/5 parts · 118 clipped/);
  await page.click("summary");
  for(const path of await page.locator("nav a").evaluateAll(links=>links.map(a=>a.href))){
    const asset = await page.request.get(path);
    assert.ok(asset.ok());
    const data = await asset.text();
    if (path.endsWith(".md")) assert.match(data,/^# R70/);
    else assert.match(data,/^[a-zA-Z0-9]+,[a-zA-Z0-9]+,/);
  }
  assert.equal(await page.evaluate(()=>players.length),0);
}

async function night(page) {
  await page.waitForSelector('main:not([inert])');
  const check = () => page.textContent('#report');
  assert.match(await check(),/7 peak voices .*5ad2ed6b/);
  assert.ok(await page.evaluate(()=>players.every(p=>p.paused)));
  await page.selectOption('#card','2');
  await page.keyboard.press('3');
  assert.match(await page.textContent('#what'),/Chime.wav missing · Soft Keys/);
  await page.selectOption('#card','1');
  await page.keyboard.press('3');
  assert.match(await page.textContent('#what'),/NIGHT 8 · Halo/);
  await page.click('#play');
  await page.waitForFunction(()=>players[0]?.currentTime>.08 && parseFloat(document.querySelector('#cursor').style.left)>0);
  await page.click('#play');
  for (const [riff,hash] of [['soft','28b9769d'],['reed','dbfa6324'],['halo','630d28ae']]) {
    await page.click('#compare [value="'+riff+'"]');
    assert.ok((await check()).endsWith(hash));
    await page.waitForFunction(()=>!players.at(-1).paused);
    await page.click('#play');
  }
  for (const score of await page.locator('#take option').evaluateAll(options=>options.map(o=>o.value))) {
    await page.selectOption('#take',score);
    assert.match(await check(),/0 starved blocks · 0 clips/);
  }
  await page.selectOption('#take','night');
  assert.match(await check(),/5 peak voices .*6bfad387/);
  const [file]=await Promise.all([page.waitForEvent('download'),page.click('#save')]);
  const wav=fs.readFileSync(await file.path());
  assert.equal(wav.readUInt32LE(24),48000);
  assert.equal(wav.readUInt16LE(22),2);
  assert.equal(wav.length,44+737280*4);
  const left=Buffer.alloc(737280*2);
  for(let i=0;i<737280;i++) {
    const sample=wav.readInt16LE(44+4*i);
    assert.equal(sample,wav.readInt16LE(46+4*i));
    left.writeInt16LE(sample,2*i);
  }
  assert.equal(crypto.createHash('sha256').update(left).digest('hex'),
               '104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625');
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
  await page.click("#soundToggle");
  for (const dest of links) {
    await page.goto(dest);
    assert.equal(await page.getAttribute("#soundToggle","aria-pressed"),"true",dest);
    const url = new URL(dest);
    switch (url.pathname.split("/").pop()) {
      case "night.html":
        await night(page);
        break;
      case "capacity.html":
        await capacity(page);
        break;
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
      case "starter.html": {
        await page.waitForSelector("#lab:not([inert])");
        assert.match(await page.textContent("#digest"), /b71a740e/);
        assert.equal(await page.evaluate(() => players.length),0);
        await page.click("#zoom");
        assert.equal(await page.textContent("#zoom"), "Full scale");
        await page.click('#scores [value="3"]');
        assert.equal(await page.textContent("#clips"), "0 clipped");
        assert.equal(await page.textContent("#voices"), "8 voices");
        const [file] = await Promise.all([page.waitForEvent("download"),page.click("#save")]);
        const pcm = fs.readFileSync(await file.path());
        assert.equal(pcm.readUInt32LE(24),48000);
        assert.equal(crypto.createHash("sha256").update(pcm.subarray(44)).digest("hex"),
                     "23bc6e74a5c516da3826d7c1b1e505a86832d7bcf2cd3025839d13e9b8437492");
        await page.selectOption("#instrument","4");
        assert.equal(await page.textContent("#clips"),"1,256 clipped");
        await page.selectOption("#instrument","0");
        assert.equal(await page.textContent("#voices"),"2 voices");
        await page.keyboard.press("a");
        await page.waitForFunction(()=>players.length===1 && players[0].currentTime>0 && !document.querySelector("#cursor").hidden);
        assert.match(await page.textContent("#story"),/^C4/);
        await page.selectOption("#instrument","7");
        await page.click('#scores [value="1"]');
        await page.click("#play");
        await page.waitForFunction(()=>players[1]?.currentTime>.08);
        await page.click("#play");
        assert.ok(await page.evaluate(()=>players.every(p=>p.muted && p.paused)));
        await page.selectOption("#board","pico");
        assert.match(await page.textContent("#saving"),/528 bytes/);
        await page.click('a[href="#yd"]');
        assert.match(await page.textContent("#budget"),/666.67 µs/);
        assert.equal(await page.locator("#metersYD button").count(),4);
        assert.match(await page.textContent('[data-path="shared"]'),/407.84 µs0 \/ 2,700 late/);
        assert.match(await page.textContent('[data-path="quiet8"]'),/14,337.02 µs750 \/ 900 late/);
        const counts = () => page.locator('#pressureYD strong').allTextContents();
        assert.deepEqual(await counts(),["Soft Keys · 13 on time","Compact · 12 on time"]);
        await page.click('#widths button[value="64"]');
        assert.match(await page.textContent("#edgeYD"),/2.09 µs/);
        assert.deepEqual(await counts(),["Soft Keys · 14 on time","Compact · 13 on time"]);
        await page.selectOption("#phraseYD","unison");
        await page.click('[data-path="compact"]');
        assert.match(await page.textContent("#digest"),/c7f2f80d/);
        assert.equal(await page.inputValue("#instrument"),"7");
        await page.selectOption("#gainYD","2");
        await page.selectOption("#phraseYD","chord");
        await page.click('[data-path="next2"]');
        assert.match(await page.textContent("#digest"),/04bb7647/);
        assert.equal(await page.textContent("#status"),"");
        assert.equal(await page.evaluate(()=>players.length),2);
        break;
      }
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
