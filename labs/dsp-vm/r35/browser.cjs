"use strict";
const {chromium} = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const root = new URL(process.argv[2] || "http://localhost:8101/");
const samples = require("./results/layout.json");
const stop = () => assert.ok(!fs.existsSync("/tmp/minimidi-watch-20261219/STOP"));
async function test(browser,width) {
  stop();
  const mobile = width < 500;
  const page = await browser.newPage({viewport:{width,height:900},isMobile:mobile,hasTouch:mobile});
  const errors = [];
  page.on("pageerror", e => errors.push(e.message));
  page.on("response", r => {if(r.status()>=400) errors.push(r.url())});
  page.setDefaultTimeout(4500);
  await page.route("**/*",route=>{
    const url = route.request().url();
    if(url.startsWith(root.href)||/^(blob|data):/.test(url)) return route.continue();
    if(url===new URL("/minimidi",root).href) return route.fulfill({body:"Labs",contentType:"text/html"});
    errors.push(url);return route.abort();
  });
  const click = async target=>{
    stop();
    const item = page.locator(target).first();
    await (mobile ? item.tap() : item.click());
  };
  const fit = async () => assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth <= innerWidth));
  const read = id => page.textContent("#"+id);
  const match = async i=>{
    const snapshot = samples[i];
    const pages = await page.locator("#pages > *").evaluateAll(tiles=>tiles.map(tile =>
      tile.classList.contains("gap")?".":tile.classList.contains("data")?"D":tile.textContent[0]).join(""));
    assert.equal(pages,snapshot.pages,snapshot.stage);
    assert.equal(Number(await read("free")),snapshot.free);
    assert.equal(Number(await read("longest")),snapshot.longest);
    const mask = await page.locator("#sounds button").evaluateAll(items=>items.reduce((mask,el,i)=>
      mask|(el.getAttribute("aria-pressed")==="true"?1<<i:0),0));
    assert.equal(mask,snapshot.roots);
    await fit();
  };
  await page.goto(new URL("demos.html",root).href);
  await click('a[href="pool.html"]');
  try { await page.waitForSelector("main:not([inert])"); }
  catch(e) {console.error(errors,await read("status"));throw e;}
  await match(1);
  assert.equal(await read("before"),"1242.9 µs");
  assert.equal(await read("after"),"432.4 µs");
  await page.selectOption("#percentile","2");
  assert.equal(await read("after"),"432.5 µs");
  await page.selectOption("#reads","0");
  assert.equal(await read("after"),"431.7 µs");
  for (const bus of ["0","1","2","3"]) {
    for (const metric of ["2","1","0"]) {
      await page.selectOption("#reads",bus);
      await page.selectOption("#percentile",metric);
      assert.equal(await page.locator("#setupRows tr").count(),8);
      assert.equal(await page.locator("#voiceRows tr").count(),4);
      assert.ok(parseFloat(await read("before"))>1200 && parseFloat(await read("after"))<450);
    }
  }
  await page.locator("#timing").screenshot({path:"build-r35/timing-"+width+".png"});
  await click("#load");
  await match(1);
  assert.match(await read("status"),/31 pages free/);
  await click("#pack");
  await match(2);
  assert.match(await read("status"),/Moved 33/);
  await click("#load");
  await match(3);
  for(const name of ["FM1","FM5","FM32"]) await click('[aria-label="VM '+name+'"]');
  await match(4);
  assert.match(await read("status"),/Zero extra pages/);
  await page.screenshot({path:"build-r35/pool-"+width+".png",fullPage:true});
  await click('[data-owner="10"]');
  await click("#pack");
  await match(5);
  assert.match(await read("status"),/Moved 37/);
  await click("#load");
  await match(6);
  for(const name of ["FM1","FM5","FM32","FM2"]) await click('[aria-label="Native '+name+'"]');
  await match(7);
  await click("#clear");
  assert.equal(await read("free"),"64");
  await page.fill("#amount","64");
  await click("#add");
  await click("#load");
  assert.match(await read("status"),/Out of space/);
  await click("#restart");
  await match(1);
  await click("#split");
  assert.equal(await read("size"),"6");
  await click('[aria-label="Native FM1"]');
  assert.equal(await read("size"),"5");
  await click("#clear");
  await click("#load");
  assert.equal(await read("size"),"18");
  await click("#kit");
  await match(1);
  await click("summary");
  for(const width of [320,360,568,811,1024,1366]) {
    await page.setViewportSize({width,height:820});
    await fit();
  }
  assert.deepEqual(errors,[]);
  await page.locator("a").first().press("Enter");
  await page.waitForURL(new URL("/minimidi",root).href);
  console.log(width,"px · Arm layouts, compaction, sharing, rejection, release, split, resize, home passed");
  await page.close();
}
(async()=>{
  const browser=await chromium.launch({args:["--mute-audio","--disable-audio-output","--disable-background-networking"]});
  try {for(const w of [1280,375]) await test(browser,w);}
  finally {await browser.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
