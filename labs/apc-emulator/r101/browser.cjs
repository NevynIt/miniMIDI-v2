const assert = require("node:assert/strict");
const { chromium } = require("playwright");
(async () => {
  const b = await chromium.launch({ args: ["--mute-audio", "--disable-audio-input", "--disable-audio-output"] });
  try {
    const url = process.env.R101_URL || "http://127.0.0.1:8103/";
    const errors = [];
    const p = await b.newPage({ viewport: { width: 1370, height: 890 }, hasTouch: true });
    p.on("pageerror", e => errors.push(e.message));
    p.setDefaultTimeout(4500);
    await p.addInitScript(() => {
      window.probe = { contexts: 0, nonzero: 0, disconnected: 0 };
      window.AudioContext = class extends AudioContext {
        constructor(opts) { super({ ...opts, sinkId: { type: "none" } }); ++probe.contexts; }
        createBufferSource() {
          const s = super.createBufferSource(), start = s.start.bind(s), disconnect = s.disconnect.bind(s);
          s.start = (...a) => {
            if (s.buffer.getChannelData(0).some(v => v !== 0)) ++probe.nonzero;
            start(...a);
          };
          s.disconnect = () => { ++probe.disconnected; disconnect(); };
          return s;
        }
      };
    });
    await p.goto(url);
    await p.getByRole("link", { name: "Eight bars on Alpha" }).click();
    await p.waitForFunction(() => document.querySelector("#position").innerText === "Stopped");
    await p.screenshot({path:"build/r101/desktop.png", fullPage:true});
    const text = id => p.locator(id).innerText();
    assert.equal(await text("#sound"), "Enable sound");
    assert.equal(await p.evaluate(() => probe.contexts), 0);
    assert.equal(await p.locator(".brand").getAttribute("href"), "/minimidi");
    await p.click("#show");
    await p.waitForFunction(() => document.querySelector("#hits").innerText !== "0 flash hits");
    assert.equal(await p.evaluate(() => probe.contexts), 0);
    await p.click("#sound");
    await p.waitForFunction(() => probe.nonzero > 0);
    assert.equal(await text("#sound"), "Mute sound");
    await p.waitForFunction(() => document.querySelector("#position").innerText === "Bar 2 of 8");
    assert.equal(await p.locator("apc-key-25 .key[data-score]").count(),3);
    assert.equal(await p.locator("apc-key-25 .sustain[data-score]").count(),1);
    await p.screenshot({path:"build/r101/show.png", fullPage:true});
    await p.click("#panic");
    assert.equal(await text("#position"), "Panic");
    assert.ok(await p.isDisabled("#show"));
    await p.locator("apc-key-25 .record").click();
    assert.equal(await text("#position"), "Panic");
    await p.click("#play");
    await p.waitForFunction(() => document.querySelector("#position").innerText.startsWith("Step"));
    await p.click("#stop");
    await p.click("#sound");
    assert.equal(await text("#sound"), "Enable sound");
    assert.ok(await p.evaluate(() => probe.disconnected > 0));
    await p.selectOption("#bank", "0");
    assert.equal(await text("#hits"), "Synth only");
    await p.click("[data-pad='37']");
    assert.equal(await text("#view"), "Play");
    await p.locator("apc-key-25 [data-note='16']").tap();
    await p.click("[data-pad='38']");
    assert.equal(await text("#view"), "Voice");
    await p.selectOption("#bank","1");
    await p.click("#focus");
    const hits = Number.parseInt(await text("#hits"));
    await p.keyboard.down("w");
    await p.waitForFunction(n => parseInt(document.querySelector("#hits").innerText) > n, hits);
    await p.keyboard.up("w");
    const master = await text("#master");
    await p.locator("apc-key-25 .knob").last().press("ArrowUp");
    assert.notEqual(await text("#master"), master);
    await p.setViewportSize({width:390,height:844});
    await p.screenshot({path:"build/r101/mobile.png",fullPage:true});
    assert.ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    await p.getByRole("link", { name: "R105 play card" }).press("Enter");
    await p.waitForURL("**/r101/#r105");
    assert.ok((await text("#r105")).includes("D5 · A5 · F5 · D5"));
    assert.equal(await text("#sound"), "Enable sound");
    await p.route("**/minimidi", route => route.fulfill({ contentType:"text/html", body:"Labs" }));
    await p.locator("header .brand").press("Enter");
    await p.waitForURL("**/minimidi");
    assert.deepEqual(errors, []);
    console.log("PASS",url,"R101 muted Chromium · gesture, Kit, K8, keyboard, show, Panic, fresh Play, mute, bank, mobile, Labs link");
  } finally { await b.close(); }
})();
