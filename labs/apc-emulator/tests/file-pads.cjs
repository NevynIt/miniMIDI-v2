// Isolated virtual devices, private throwaway storage, no MIDI or audio permissions.
const { chromium } = require("playwright");
const { pathToFileURL } = require("node:url");
const assert = require("node:assert/strict");
const target = { "Night-8": "set.html", Chooser: "map.html", Surfaces: "surfaces.html" };
const errors = [];

async function check(browser, demo) {
  const local = process.env.APC_TEST_SERVER === "1";
  const c = await browser.newContext({permissions: [], offline: !local, serviceWorkers:"block",
    viewport:{width:1440,height:950}});
  const p = await c.newPage();
  p.setDefaultTimeout(3000);
  p.on("pageerror", e => errors.push(e.message));
  await p.route("**/*", r => {
    const url = new URL(r.request().url());
    return url.protocol === "file:" || (local && url.origin === "http://127.0.0.1:8103") ?
      r.continue() : r.abort();
  });
  await p.addInitScript(() => {
    function blocked() {throw Error("Unavailable in offline test")}
    for (const prop of ["Audio","AudioContext","webkitAudioContext","WebSocket","RTCPeerConnection"])
      Object.defineProperty(window,prop,{value:blocked});
    for (const prop of ["mediaDevices","requestMIDIAccess","usb","serial","hid"])
      Object.defineProperty(navigator,prop,{get:blocked});
    HTMLMediaElement.prototype.play = blocked;
  });
  const url = local ? "http://127.0.0.1:8103/" + target[demo] :
    pathToFileURL("build/APC-" + demo + ".html").href;
  const night = demo === "Night-8", surface = demo === "Surfaces";
  const device = p.locator("apc-key-25");
  const button = n => device.locator('[data-note="' + n + '"]');
  const tap = n => button(n).click();
  const lights = () => device.evaluate(d => Array.from({length:40}, (_,i) => d.led(i)));
  const led = n => device.evaluate((d,n) => d.led(n), n);
  const title = () => p.innerText("#slot-guide h2");
  const hidden = sel => p.locator(sel).isHidden();
  const reading = () => device.evaluate(d => d.hasAttribute("data-reading"));
  try {
    await p.goto(url + "?oled=off&slots=grid#files");
    await button(0).waitFor();
    assert.equal(await hidden("#monitor"),true);
    assert.equal(await title(), "Choose a pad");
    assert.equal(await p.isChecked("#labels"),false);
    assert.equal(await p.inputValue("#pad-print"),"");
    const print = n => button(n).evaluate(b => getComputedStyle(b,"::before").content);
    assert.equal(await print(0),"none");
    assert.equal(await device.locator(".key .legend").first().isVisible(),false);
    await p.selectOption("#pad-print","coords");
    assert.equal(await print(0),'"A5"');
    assert.equal(await print(32),'"A1"');
    await p.check("#labels");
    assert.equal(await print(0),'"A5"');
    await p.uncheck("#labels");
    await p.selectOption("#pad-print","");
    assert.equal(await hidden("#read-pads"),true);
    for(const n of [32,39,7,0]){
      await tap(n);
      assert.equal(await title(),({32:"A1",39:"H1",7:"H5",0:"A5"})[n] + " · Empty");
    }
    await tap(64);
    assert.equal(await title(),"A5 · Save?");
    assert.equal((await led(64)).mode,"blink");
    assert.equal((await led(0)).mode,"pulse");
    assert.equal(await reading(),false);
    await tap(65); await tap(7);
    assert.equal(await title(),"A5 · Save?");
    await tap(71);
    assert.equal(await title(),"A5 · Empty");
    await tap(64); await tap(64);
    assert.equal(await title(),"A5 · Saved");
    await tap(71);
    assert.equal((await led(0)).color, "#4CFF88");
    await tap(0); await tap(65);
    assert.equal(await title(),"A5 · Replace?");
    await tap(71);
    await tap(65); await tap(65);
    assert.equal(await title(),"A5 · Saved");
    await tap(66); assert.equal(await title(),"A5 · Boot?");
    await tap(66); await tap(7);
    assert.equal((await led(0)).color,"#874CFF");
    await tap(64); await tap(64);
    assert.equal(await title(),"H5 · Saved");
    await tap(0);
    if (night) {
      await tap(67); assert.equal(await title(),"A5 · Load?");
      await tap(67);
      assert.match(await p.innerText("#current"),/^A5/);
      assert.match(await p.innerText("#boot"),/boot · A5/);
    } else assert.equal(await led(67),null);
    if (process.env.PAD_SHOTS) await p.screenshot({path:"build/bank-" + demo + ".png"});
    await p.uncheck("#labels");
    await p.check("#display");
    assert.equal(await hidden("#monitor"),false);
    await p.uncheck("#display");
    await p.check("#labels");
    await tap(69);
    assert.equal(await hidden("#slot-guide"),true);
    await tap(32);
    for(const n of [28,32,5,5,6,23,14]) await tap(n);
    assert.equal(await reading(),false);
    const before = await lights();
    await tap(68);
    assert.equal(await reading(),true);
    const first = await lights();
    assert.deepEqual(first.map((l,i)=>l ? i : -1).filter(n=>n>=0),
      [1,4,6,8,10,12,14,18,20,21,22,26,28,30,34,37]);
    await p.waitForTimeout(740);
    assert.notDeepEqual(await lights(), first);
    await tap(68); assert.deepEqual(await lights(),before);
    await tap(7);
    assert.equal(await reading(),false);
    await tap(68);
    assert.deepEqual(await lights(),first);
    await p.check("#display");
    assert.equal(await reading(),false);
    assert.equal(await hidden("#read-pads"),true);
    await p.uncheck("#display");
    await tap(13); await tap(13);
    await tap(69);
    await tap(0);
    assert.equal(await title(),"A5 · Saved");
    if (surface) {
      await p.click("#card");
      assert.equal(await title(),"A5 · Blocked");
      await tap(65);
      await p.click("#card");
      assert.equal(await title(),"A5 · Saved");
    }
    if (night) {
      await p.waitForFunction(()=> document.querySelector("#cardStatus").innerText.startsWith("Saved in"));
      await p.reload();
      await button(0).waitFor();
      assert.match(await p.innerText("#current"),/^A5/);
      assert.equal((await led(0)).color, "#874CFF");
    }
    await p.goto(url + "?oled=off&slots=keys#files");
    await button(0).waitFor();
    assert.equal(await p.inputValue("#pad-print"),"keys");
    assert.equal(await p.isChecked("#labels"),false);
    assert.equal(await print(0),'"U"');
    assert.equal(await print(30),'"5"');
    assert.equal(await led(0),null);
    await tap(0); await tap(30); await tap(7); await tap(64);
    assert.equal(await title(),"·· · Type slot");
    await tap(32); await tap(5); await tap(7);
    assert.equal(await title(),"A· · Type slot");
    await tap(29); await tap(15); await tap(30);
    assert.equal(await title(),"A5 · Type slot");
    assert.equal(await led(64),null);
    await tap(7);
    assert.equal(await title(), night ? "A5 · Saved" : "A5 · Empty");
    await tap(0);
    assert.equal(await title(), night ? "A5 · Saved" : "A5 · Empty");
    assert.equal(await led(0),null);
    await tap(71);
    await tap(26); await tap(30); await tap(7);
    assert.equal(await title(),"H5 · " + (night ? "Saved" : "Empty"));
    await tap(13); await tap(26); await tap(37); await tap(7);
    assert.equal(await title(),"H1 · Empty");
    await tap(64);
    assert.equal(await title(),"H1 · Save?");
    assert.equal((await led(26)).mode,"pulse");
    assert.equal((await led(37)).mode,"pulse");
    assert.equal(await led(39),null);
    await tap(64);
    assert.equal(await title(),"H1 · Saved");
    assert.equal((await led(26)).color,"#4CFF88");
    await tap(65); await tap(13);
    assert.equal(await title(),"H1 · Saved");
    if (night) {
      await tap(67); await tap(67);
      assert.match(await p.innerText("#current"),/^H1/);
    }
    await tap(71);
    await tap(32); await tap(30);
    if (process.env.PAD_SHOTS) await p.screenshot({path:"build/keys-" + demo + ".png"});
    for (const width of [320,390,720,850,1024,1366]) {
      await p.setViewportSize({width,height:960});
      assert(await p.evaluate(()=>document.documentElement.scrollWidth <= innerWidth+1), demo+" overflows at "+width);
    }
    console.log("Passed",demo,"· Grid and Keypad");
  } catch(e) {
    console.error(demo,errors,await p.locator("body").innerText().then(s=>s.slice(0,900)));
    throw e;
  } finally { await c.close(); }
}

(async()=>{
  const browser = await chromium.launch({args:["--mute-audio","--disable-audio-input",
    "--disable-audio-output","--disable-background-networking","--disable-component-update"]});
  try {
    for(const demo of Object.keys(target)) await check(browser,demo);
    assert.deepEqual(errors,[]);
  } finally {await browser.close();}
})().catch(err=>{console.error(err); process.exitCode = 1;});
