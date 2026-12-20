"use strict";
// Exercise the delivered local file with network disabled and no audio route.
const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const {pathToFileURL}=require("node:url");
const {chromium}=require("playwright");
const root=path.join(__dirname,"../build-r27");
async function download(page,id){
  const [file]=await Promise.all([page.waitForEvent("download"),page.locator("#"+id).click()]);
  return fs.readFileSync(await file.path());
}
async function check(browser,width){
  const page=await browser.newPage({offline:true,viewport:{width,height:850}});
  const errors=[];
  page.on("pageerror",err=>errors.push(String(err)));
  page.on("request",r=>{if(!r.url().startsWith("file:")) errors.push(r.url())});
  await page.addInitScript(()=>{
    for(const key of ["Audio","AudioContext","webkitAudioContext","OfflineAudioContext"])
      window[key]=class {constructor(){throw Error("No sound device")}};
  });
  await page.goto(pathToFileURL(path.join(root,"Undertow.html")).href);
  await page.waitForFunction(()=>document.querySelector("#state").textContent==="Preview");
  const field=s=>page.locator(s);
  assert.equal(await field("a").getAttribute("href"),"/minimidi");
  assert.equal(await field("audio,video").count(),0);
  assert.equal(await field("#counter").textContent(),"28 notes · 0 clips");
  assert.equal(await field("#frame").inputValue(),"288124");
  assert.equal(await field(".signal").first().textContent(),"Read 26082");
  assert.ok((await download(page,"wav")).equals(fs.readFileSync(path.join(root,"live.wav"))));
  await field("#key").selectOption("0");
  assert.equal(await field("#counter").textContent(),"0 notes · 0 clips");
  await field("#key").selectOption("60");
  await field("#hits").selectOption("2");
  assert.equal(await field("#counter").textContent(),"16 notes · 0 clips");
  await field("#hits").selectOption("1");
  await field("#slow").click();
  assert.ok((await download(page,"wav")).equals(fs.readFileSync(path.join(root,"all48.wav"))));
  await field("#jump").selectOption("22");
  assert.equal(await field(".signal").nth(2).textContent(),"Read 100");
  assert.equal(await field(".signal").first().textContent(),"Read 0");
  assert.match(await field("#arpStatus").textContent(),/C4.*Rising edge/);
  const csv=(await download(page,"trace")).toString().trim().split("\n");
  assert.equal(csv.length,193);
  const get=(k)=>csv[23].split(",")[csv[0].split(",").indexOf(k)];
  assert.deepEqual(["frame","drumEnv","filterIn","filterFrom","on"].map(get),["22","7720","0","0","60"]);
  await field("#fast").click();
  await field("#demo").click();
  assert.equal(await field("#log button").count(),6);
  assert.equal(await field("#frame").inputValue(),"151451");
  assert.equal(await field(".signal").first().textContent(),"Read 2791");
  await field("#prev").click();
  assert.equal(await field(".signal").first().textContent(),"Read 18907");
  await field("#next").click();
  assert.ok((await download(page,"wav")).equals(fs.readFileSync(path.join(root,"repatch.wav"))));
  await field("#reset").click();
  await field("#run").click();
  await page.waitForFunction(()=>+document.querySelector("#frame").value>1800);
  await field("#swap").click();
  await field("#key").selectOption("65");
  await field("#hits").selectOption("2");
  await field("article").nth(2).locator("select").nth(1).selectOption("32");
  await field("#run").click();
  assert.equal(await field("#state").textContent(),"Paused");
  await field("article").nth(1).locator("select").first().selectOption("0");
  const boundary=await page.evaluate(()=>end);
  assert.ok(boundary>1800 && boundary<576000);
  await field("#run").click();
  await field("#finish").click();
  const result=await page.evaluate(()=>({
    end,first:historyRows[1].at,current:historyRows.at(-1),clips:vm._clipped(),
    width:document.documentElement.scrollWidth,
    remaining:historyRows.at(-1).at<end && at(historyRows.at(-1).at,"send")
  }));
  assert.ok(result.first>0 && result.first<=boundary);
  assert.equal(result.current.at,boundary);
  assert.deepEqual(result.current.patch,[2,120,1,0,117,1,3,52,32,65,2]);
  assert.equal(result.remaining,0);
  assert.equal(result.clips,0);
  assert.equal(result.end,576000);
  assert.ok(result.width<=width);
  assert.deepEqual(errors,[]);
  console.log(width+" px offline. WAV x3 and scope CSV exact, live edits, pause, release and finish passed.");
  await page.close();
}
(async()=>{
  const browser=await chromium.launch({args:["--mute-audio","--disable-background-networking"]});
  try { for(const w of [1200,390]) await check(browser,w) }
  finally {await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
