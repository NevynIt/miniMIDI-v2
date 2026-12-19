// Optional consumer smoke test. Use isolated browser profiles against the
// existing local Virtual Rig service. The second pass substitutes only the
// producing lab's scripts in that test browser. No files change in the rig.
const assert = require("node:assert/strict");
const path = require("node:path");
const { chromium } = require("playwright");
const root = "http://127.0.0.1:8106/";
async function exercise(browser, local) {
  const c = await browser.newContext({ viewport: { width: 1440, height: 980 } });
  c.setDefaultTimeout(6500);
  const served = new Set(), errors = [];
  if (local) await c.route(root + "surfaces/*.js", route => {
    const name = new URL(route.request().url()).pathname.split("/").pop();
    served.add(name);
    return route.fulfill({ path:path.resolve(__dirname,"../web/surfaces",name) });
  });
  await c.addInitScript(() => {
    window.AudioContext = class extends AudioContext {
      constructor(options) { super({...options,sinkId:{type:"none"}}); }
    };
    window.midi = [];
    window.SharedWorker = class extends SharedWorker {
      constructor(...params) {
        super(...params);
        this.port.addEventListener("message", ({data:m}) => {
          if (m.type === "state") window.wiring = m.rig;
          if (m.type === "trace") midi.push(m);
          if (m.type === "levels" && m.peaks[7] && m.peaks[8]) window.stereo = true;
        });
      }
    };
  });
  async function tab(name) {
    const p = await c.newPage();
    p.on("pageerror", e => errors.push(e.message));
    await p.goto(root+name+".html");
    await p.waitForFunction(() => window.wiring);
    return p;
  }
  const apc = await tab("apc"), seq = await tab("sequencer");
  const patch = await tab("patchbay"), mixer = await tab("mixer");
  const mode = name => apc.locator("[data-mode="+name+"]").click();
  const hit = n => apc.locator("#apc [data-note='"+n+"']").click();
  await mixer.click("#listen");
  await apc.waitForFunction(() => wiring.score && wiring.owner);
  await mode("Patchbay");
  await hit(33);
  await patch.waitForFunction(() => wiring.players[1].sources & 1);
  await hit(83);
  await apc.waitForFunction(() => document.querySelector("#surfaceInfo").textContent.includes("Top row"));
  await apc.locator("#apc .pad[data-note='25']").hover();
  await apc.mouse.down();
  await apc.keyboard.press("q");
  await apc.mouse.up();
  await seq.waitForFunction(() => window.scoreRig.snapshot().tracks[0].steps[1]?.pitch === 60);
  await mode("Lanes");
  await apc.waitForFunction(() => document.querySelector("#apc").led(33)?.brightness === 100);
  await seq.click('[data-cell="0,1"]');
  await apc.waitForFunction(() => document.querySelector("#apc").led(33)?.brightness === 10);
  assert(!await apc.evaluate(() => midi.some(t => t.input < 2)));
  await mode("Patterns");
  await hit(24);
  await seq.waitForFunction(() => window.scoreRig.snapshot().tracks[0].slot === 1);
  await hit(91);
  await apc.waitForFunction(() => wiring.playing && window.stereo);
  await mode("Mixer");
  await hit(16);
  await mixer.waitForFunction(() => wiring.strips[0].level === 50);
  await mode("Sends");
  await hit(16);
  await patch.waitForFunction(() => wiring.strips[0].routes === 7);
  await hit(81);
  await mixer.waitForFunction(() => !wiring.playing);
  assert.deepEqual(errors,[]);
  if (local) assert.deepEqual([...served].sort(),["bridge.js","controller.js","labels.js","pages.js"]);
  console.log("Four-tab browser check OK ·",local ? "producer scripts" : "rig scripts",
    "· APC → patch and score → APC, stereo, launch, mixer, sends, stop");
  await c.close();
}
(async () => {
  const browser = await chromium.launch({ args:["--disable-audio-output","--mute-audio"] });
  try {
    await exercise(browser,false);
    await exercise(browser,true);
  } finally { await browser.close(); }
})().catch(err => { console.error(err); process.exitCode = 1; });
