"use strict";
// Verify the deployed Studio, with user interaction and a digital sink only.
const {chromium}=require("playwright");
const assert=require("node:assert/strict");
const fs=require("node:fs");
const root=new URL(process.argv[2]||"http://localhost:8101/");
function stop(){assert.ok(!fs.existsSync("/tmp/minimidi-watch-20261219/STOP"));}
async function test(browser,width){
  stop();
  const mobile=width<500;
  const page=await browser.newPage({viewport:{width,height:860},hasTouch:mobile,isMobile:mobile});
  page.setDefaultTimeout(5000);
  const errors=[],worker=[];
  page.on("pageerror",e=>errors.push(e.message));
  page.on("response",r=>{
    if(r.status()>=400) errors.push(r.url());
    if(r.url().endsWith("/r17.js")) worker.push(r.url());
  });
  await page.route("**/*",route=>{
    const url=route.request().url();
    if(url.startsWith(root.href)||/^(blob|data):/.test(url)) return route.continue();
    if(url===new URL("/minimidi",root).href) return route.fulfill({body:"Labs",contentType:"text/html"});
    errors.push(url);return route.abort();
  });
  await page.addInitScript(()=>{
    for(const key of ["requestMIDIAccess","mediaDevices","usb","serial"])
      Object.defineProperty(navigator,key,{value:undefined});
    window.clock={opened:0, closed:0, chunks:0, silent:0, peak:0};
    window.AudioContext=class {
      constructor(){++clock.opened;this.t=performance.now();this.destination={};}
      get currentTime(){return (performance.now()-this.t)/1000;}
      async resume(){}
      async close(){++clock.closed;}
      createBuffer(n,size,rate){return new AudioBuffer({length:size,sampleRate:rate,numberOfChannels:n});}
      createBufferSource(){
        return {connect(){},start(){
          const out=this.buffer.getChannelData(0);
          ++clock.chunks;
          if(!out.some(x=>x)) ++clock.silent;
          clock.peak=Math.max(clock.peak,...out.map(Math.abs));
        }};
      }
    };
  });
  const click=id=>mobile?page.tap(id):page.click(id);
  const text=(id,contains)=>page.waitForFunction(([selector,part])=>document.querySelector(selector).textContent.includes(part),[id,contains]);
  const fit=async()=>assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth &&
     [...document.querySelectorAll("canvas,button,select,.bay,section")].every(e=>e.getBoundingClientRect().right<=innerWidth+.5)));
  const shot=async label=>{await fit();await page.screenshot({path:"build-r17/"+label+width+".png"});};
  await page.goto(new URL(mobile?"demos.html":"./",root).href);
  await click('a[href="native.html"]');
  await text("#feedback","Load Wire");
  await shot("first");
  assert.ok(worker.length);
  assert.equal(await page.evaluate(()=>clock.opened),0);
  assert.equal(await page.locator("a").first().getAttribute("href"),"/minimidi");
  assert.equal(await page.locator("a").first().locator("svg").count(),1);
  assert.ok(await page.isDisabled("#swap"));
  assert.ok(await page.locator("#feedback").evaluate(e=>e.getBoundingClientRect().bottom<=innerHeight));
  await click("#listen");
  await page.waitForFunction(()=>clock.chunks>=4);
  await click("#stage"); await text("#feedback","table address");
  await click("#swap"); await text("#live","Wire · Slot B");
  assert.ok(await page.isDisabled("#stage"));
  await shot("wire");
  await page.locator("#bite").press("Home"); await text("#biteValue","0");
  await page.locator("#bite").press("End"); await text("#biteValue","127");
  await page.locator("#colour").press("End"); await text("#colourValue","127");
  for(let i=1;i<=4;i++) {
    stop();
    if(mobile) await click("#chords button:nth-child("+(i%4+1)+")");
    else await page.keyboard.press("sdfa"[i-1]);
    assert.equal(await page.locator("#chords button").nth(i%4).getAttribute("aria-pressed"),"true");
    await page.waitForTimeout(100);
  }
  await click("#swap"); await text("#live","Glass");
  for(const [file,msg] of [["mist","relative address"],["m0","Cortex-M0+"],["hard","ABI"]]) {
    await page.selectOption("#file",file);await click("#stage");await text("#feedback",msg);
    await text("#slotB strong","Wire · PIC");
  }
  await shot("refusal");
  await click("#swap");await text("#live","Wire · PIC");
  await click("#swap");await text("#live","Glass");
  await click("#listen");
  const firstTake=await page.evaluate(()=>clock.chunks);
  assert.ok(await page.evaluate(()=>clock.closed===1 && !clock.silent && clock.peak>0 && clock.peak<1));
  for (const [i,n] of [561,643,685,726,767,805].entries()) {
    await click("#poly button:nth-child("+(i+1)+")");await text("#peak",n+" µs");
  }
  await text("#timing","99 missed");
  await page.locator("#lead").press("Home"); await text("#misses","10,240");
  await page.locator("#lead").press("End");
  await page.locator("#lead").press("ArrowLeft");
  await text("#blocks","11 blocks");assert.equal(await page.textContent("#misses"),"0");
  await click("summary");await page.locator("details p").last().scrollIntoViewIfNeeded();
  await shot("limits");
  await click("summary");
  await click('a[href="demos.html"]');
  await click('a[href="native.html"]'); await text("#feedback","Load Wire");
  await click("#stage");await text("#feedback","table address");
  if(process.env.R17_EXPLORE && !mobile) {
    await click("#listen");
    for(let i=0;i<32;i++) {
      stop();
      await click("#swap");
      await page.keyboard.press("dfas"[i%4]);
      await page.setViewportSize({width:[1280,790,900,570,360,320,375,1060][i%8],height:860});
      await fit();
      await page.waitForTimeout(970);
    }
    await click("#listen");await text("#live","Glass");
    assert.ok(await page.evaluate(()=>clock.chunks>800 && !clock.silent));
  }
  assert.deepEqual(errors,[]);
  console.log(width+" px",firstTake+" buffers","worker, touch/keys, audio buffers, swap, rejection, timing and layout passed");
  await page.locator("a").first().press("Enter");
  await page.waitForURL(new URL("/minimidi",root).href);
  await page.close();
}
(async()=>{
  const browser=await chromium.launch({args:["--mute-audio","--disable-audio-output","--disable-background-networking"]});
  try { for(const width of [375,1280]) await test(browser,width); }
  finally {await browser.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
