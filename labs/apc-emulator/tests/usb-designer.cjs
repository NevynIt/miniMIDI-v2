// Build through the public designer, then compare with the downloadable images.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs/promises');
const site=new URL('standard/planner.html?plan=build',process.env.APC_URL||'http://127.0.0.1:8103/');
(async()=>{
 const browser=await chromium.launch({args:['--no-sandbox']});
 try{
   const p=await browser.newPage({viewport:{width:390,height:850},isMobile:true,hasTouch:true});
   const errors=[];
   p.on('pageerror',e=>{errors.push(e.message);console.error(e.message)});
   p.on('dialog',d=>d.accept());
   p.setDefaultTimeout(16000);
   async function preview(selector,expected){
     const [child]=await Promise.all([p.context().waitForEvent('page'),p.click(selector)]);
     await child.waitForFunction(()=>document.querySelector('#engine')?.textContent==='Local build · WASM');
     assert.equal(await child.innerText('#layers'),expected);
     await child.click('#nav button:nth-child(2)');
     await child.waitForFunction(()=>document.querySelector('#hint').textContent.includes('MIDI out'));
     for(const note of [6,33,20])await child.click('apc-key-25 [data-note="'+note+'"]');
     await child.waitForSelector('apc-key-25 .key[data-index="12"][data-drum="Kick"]');
     assert.equal(await child.innerText('#layers'),'Kit');
     await child.close();
   }
   await p.goto(site.href);
   await p.locator('[data-fw="apc"]').first().click();
   await p.waitForFunction(()=>document.querySelector('#fwWorkshop').textContent.includes('APC Key 25 mk2'));
   for(const [target,board] of [['rp2040','pico'],['rp2350','pico2']]){
     await p.selectOption('#fwTarget',target);
     await p.click('[data-fw="build"]');
     console.log('Compiling',target);
     await p.waitForSelector('[data-fw="uf2"],#fwProgress.fw-error',{timeout:120000});
     const status=await p.innerText('#fwProgress');
     assert.match(status,/Firmware ready/,status);
     const [download]=await Promise.all([p.waitForEvent('download'),p.click('[data-fw="uf2"]')]);
     const buffer=await fs.readFile(await download.path());
     const served=await p.request.get(new URL('usb/apc-live-'+board+'.uf2',site).href);
     assert(served.ok());
     assert(buffer.equals(await served.body()),target+' rebuilt UF2 differs');
     assert(await p.evaluate(()=>innerWidth>=document.documentElement.scrollWidth));
     console.log(target,buffer.length,'bytes identical');
   }
   await preview('[data-fw="apcPlay"]','Felt + FM bell');
   for(const [id,target] of [['sound.kit','rp2350'],['sound.drums','rp2040']]){
     await p.goto(site.href+'&module='+id);
     await p.waitForFunction(()=>document.querySelector('#fwSpec')?.textContent.includes('With test routing'));
     assert.equal(await p.inputValue('#fwModule'),id);
     assert.match(await p.innerText('#fwSpec'),/eight tunings/);
     assert.doesNotMatch(await p.innerText('#fwSpec'),/null µs/);
     for(const kind of ['measurements','linked']){
       if(kind==='linked')await p.click('[data-fw="patch"]');
       await p.selectOption('#fwTarget',target);
       await p.click('[data-fw="build"]');
       await p.waitForSelector('[data-fw="uf2"],#fwProgress.fw-error',{timeout:120000});
       assert.match(await p.innerText('#fwProgress'),/Firmware ready/);
       const manifest=await p.request.get(new URL('designer/'+kind+'.json',site).href);
       const result=(await manifest.json())[id];
       assert((await p.innerText('#fwWorkshop')).includes('CRC '+result.crc),id+' '+kind);
       assert.equal(await p.locator('.fw-slots .used').count(),Math.ceil(result[target].bytes/2048));
       console.log(id,kind,target,result.crc);
     }
   }
   await p.goto(new URL('native/?instrument=apc',site).href);
   await p.waitForFunction(()=>document.body.textContent.includes('instrument.hpp'));
   await p.click('#tabs button:text-is("engine.hpp")');
   const original=await p.inputValue('#code');
   const edited=original.replace('preset?1:3','preset?1:1');
   assert.notEqual(edited,original);
   await p.fill('#code',edited);
   await p.click('#build');
   await p.waitForSelector('#apcPreview',{timeout:120000});
   await preview('#apcPreview','Felt');
   assert.deepEqual(errors,[]);
   console.log('APC C++ project opened in editor');
 } finally {await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
