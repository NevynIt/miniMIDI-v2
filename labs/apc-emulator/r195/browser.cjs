const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
(async()=>{
 const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--no-sandbox']});
 try{
 const page=await browser.newPage({offline:true,viewport:{width:390,height:844}});
 const errors=[];
 page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)});
 page.setDefaultTimeout(3000);
 await page.goto(pathToFileURL(process.argv[2]).href);
 await page.waitForSelector('#grid button');
 assert.equal(await page.textContent('#sound'),'Enable sound');
 await page.click('#sound');await page.waitForFunction(()=>document.querySelector('#sound').textContent==='Mute sound');
 for(const model of ['Tracks','Rhythm']){
   await page.selectOption('#model',model);
   await page.selectOption('#port',model==='Tracks'?'USB':'DIN');
   await page.click('#play');
   await page.waitForFunction(()=>document.querySelector('#head').innerText.includes('Step 5 '));
   await page.click('#grid button:nth-child(2)');
   await page.locator('#knob').press('Home');
   assert.match(await page.textContent('#log'),/No simulated return/);
   await page.click('#up');
   assert.match(await page.textContent('#log'),model==='Tracks'?/USB → ch 1   CC 80   value 1/:/DIN → ch 2   CC 25   value 1/);
   await page.click('#preset');
   assert.match(await page.textContent('#state'),/Drive 119/);
   assert.match(await page.textContent('#bank'),model==='Tracks'?/119.*104.*92/:/119.*—.*—/);
   await page.click('#stop');
   assert.match(await page.textContent('#head'),/Stopped.*0 gates/);
 }
 await page.click('#sound');
 assert.equal(await page.textContent('#sound'),'Enable sound');
 await page.click('#play');await page.click('#panic');
 assert.match(await page.textContent('#head'),/Stopped.*0 gates/);
 for(const [file,expected] of [['R188/paper.ncs',/Tracks · block/],['R189/synthetic.ncs',/Rhythm · block/]]){
   await page.setInputFiles('#one','/mnt/data/Circuit/'+file);
   await page.click('#load');
   await page.waitForTimeout(100);
   assert.match(await page.textContent('#result'),expected);
 }
 await page.setInputFiles('#one',{name:'short.ncs',mimeType:'application/octet-stream',buffer:Buffer.alloc(10)});
 await page.click('#load');
 await page.waitForFunction(()=>document.querySelector('#result').textContent.includes('unchanged'));
 assert.match(await page.textContent('#result'),/Unfamiliar/);
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
 assert.deepEqual(errors,[]);
 console.log('Offline muted Chromium 390 px, Tracks USB and Rhythm DIN, sound opt-in/mute, step 5, edit, return, preset, stop and Panic passed');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
