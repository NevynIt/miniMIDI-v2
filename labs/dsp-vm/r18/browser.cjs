"use strict";
// Exercise the actual hosted experiment. The listen controls feed only an in-memory sink.
const {chromium} = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const root = new URL(process.argv[2] || "http://localhost:8101/");
const stop = () => assert.ok(!fs.existsSync("/tmp/minimidi-watch-20261219/STOP"));
async function test(browser, width) {
  stop();
  const mobile = width < 500;
  const page = await browser.newPage({viewport:{width,height:885},hasTouch:mobile,isMobile:mobile});
  page.setDefaultTimeout(5000);
  const errors = [];
  page.on("pageerror", e=>errors.push(e.message));
  page.on("response", r=>{if(r.status()>=400) errors.push(r.url())});
  await page.route("**/*",route=>{
    const url = route.request().url();
    if(url.startsWith(root.href) || /^(blob|data):/.test(url))return route.continue();
    errors.push(url);return route.abort();
  });
  await page.addInitScript(()=>{
    for(const key of ["requestMIDIAccess","mediaDevices","usb","serial"])
      Object.defineProperty(navigator,key,{value:undefined});
    window.clock = {opened:0, closed:0, audible:0};
    window.AudioContext = window.webkitAudioContext = class {
      constructor(){++clock.opened; this.at=performance.now();this.destination={};}
      get currentTime(){return (performance.now()-this.at)/1000;}
      async resume(){}
      async close(){++clock.closed;}
      createBuffer(n,size,rate){return new AudioBuffer({length:size,sampleRate:rate,numberOfChannels:n});}
      createBufferSource(){
        return {connect(){},start(){
          if(this.buffer.getChannelData(this.buffer.numberOfChannels-1).some(x=>x!==0))++clock.audible;
        }};
      }
    };
  });
  const click = id => mobile ? page.tap(id) : page.click(id);
  const ids = () => page.locator(".ids > span:first-child b").allTextContents();
  const original = ["98E6F616","624D6960"], edited = ["FB5CC442","1C0CE14D"];
  const layout = async () => assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await page.goto(new URL("demos.html",root).href);
  await click('a[href="live-edits.html"]');
  await page.waitForSelector("main:not([inert])");
  await layout();
  assert.equal(await page.locator("a").first().getAttribute("href"),"/minimidi");
  assert.deepEqual(await ids(),original);
  assert.equal(await page.evaluate(()=>clock.opened),0);
  assert.equal(await page.textContent("#frame"),"Frame 264,000");
  await click("#stage");
  assert.equal(await page.textContent("#phase"),"Staged");
  assert.deepEqual(await ids(),original);
  await layout();
  if (mobile) await click("#activate"); else await page.locator("#activate").press("Enter");
  assert.equal(await page.textContent("#frame"),"Frame 288,064");
  assert.match(await page.textContent("#feedback"),/288,000/);
  assert.match(await page.textContent("#voices"),/4 \/ 6/);
  assert.deepEqual(await ids(),edited);
  assert.deepEqual(await page.locator(".match").allTextContents(),["Source matches","Source matches"]);
  await page.selectOption("#synth select","invalid");
  assert.ok(await page.isDisabled("#stage"));
  assert.ok(await page.isEnabled("#undo"));
  assert.deepEqual(await ids(),edited);
  await click("#undo");
  assert.deepEqual(await ids(),original);
  assert.ok(await page.isDisabled("#undo"));
  await click("#synth button");
  assert.equal(await page.textContent("#synth .match"),"Source matches");
  const code = await page.inputValue("#instrument");
  await page.fill("#instrument",code.replace("level, 185","level, 67"));
  await click("#stage");
  await page.fill("#instrument",code.replace("attack:\n","attack:\n  jmp attack\n"));
  assert.ok(await page.isDisabled("#activate"));
  await click("#stage");
  assert.match(await page.textContent("#feedback"),/preflight/);
  assert.deepEqual(await ids(),original);
  await page.selectOption("#target","2");
  await page.selectOption("#effect select","4");
  await click("#stage");
  await click("#activate");
  assert.match(await page.textContent("#feedback"),/layouts differ/);
  assert.deepEqual(await ids(),original);
  await page.selectOption("#policy","2");
  await page.selectOption("#boundary","block");
  await click("#activate");
  assert.equal((await ids())[0],original[0]);
  assert.notEqual((await ids())[1],original[1]);
  await click("#undo");
  assert.deepEqual(await ids(),original);
  await click("#restart");
  await click("#step");
  assert.equal(await page.textContent("#frame"),"Frame 264,064");
  await page.selectOption("#policy","0");
  await click("#stage");
  await click("#discard");
  assert.ok(await page.isDisabled("#activate"));
  await click("#stage");
  await click("#activate");
  assert.match(await page.textContent("#voices"),/3 on prior/);
  await page.selectOption("#boundary","block");
  await click("#undo");
  assert.deepEqual(await ids(),original);
  assert.match(await page.textContent("#voices"),/1 on prior/);
  await click("#restart");
  await page.selectOption("#target","1");
  await page.selectOption("#boundary","beat");
  await click("#run");
  await click("#stage");
  await click("#activate");
  await page.waitForFunction(()=>document.querySelector("#feedback").textContent.includes("Activated"));
  assert.deepEqual(await ids(),[edited[0],original[1]]);
  await click("#run");
  await layout();
  await click("#restart");
  await click("#listen");
  await page.waitForFunction(()=>clock.audible>2);
  await click("#stage");
  await click("#activate");
  await page.waitForFunction(()=>document.querySelector("#feedback").textContent.includes("Activated"));
  await click("#listen");
  await click("#run");
  assert.equal(await page.evaluate(()=>clock.closed),1);
  assert.equal(await page.evaluate(()=>clock.opened),1);
  assert.deepEqual(await ids(),edited);
  assert.match(await page.textContent("#memory"),/Render heap ops 0/);
  await layout();
  assert.deepEqual(await page.locator("tbody td:nth-child(2)").allTextContents(),
    ["188 / 188","0 / 188","0 / 188","0 / 188"]);
  for (const n of [3,0,1,2]) {
    const probe = 'button[data-probe="'+n+'"]';
    await click(probe);
    await page.waitForFunction(()=>document.querySelector("#probeStatus").textContent.includes("silent blocks"));
    await click(probe);
    assert.deepEqual(await ids(),edited);
  }
  assert.equal(await page.evaluate(()=>clock.closed),5);
  assert.deepEqual(errors,[]);
  await page.screenshot({path:"build-r18/edit-"+width+".png",fullPage:true});
  await page.close();
  console.log(width+"px · served WASM, edit, invalid, rollback, layout, three transitions, silent and virtual listen passed");
}
(async()=>{
  const browser=await chromium.launch({args:["--mute-audio","--disable-audio-output","--disable-background-networking"]});
  try{for(const width of [1280,375]) await test(browser,width);}
  finally{await browser.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
