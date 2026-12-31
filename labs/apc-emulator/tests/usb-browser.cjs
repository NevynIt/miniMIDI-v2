// Default replay uses WASM. Optional bench mode carries only MIDI and decoded
// packets via private Playwright pipes to the guarded runner, never HTTP.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs/promises');
const site=new URL('standard/usb/',process.env.APC_URL||'http://127.0.0.1:8103/');
const [round,claim]=process.argv.slice(2);
const bench=round&&claim;
async function connect(page,role){
 assert.equal(site.hostname,'127.0.0.1');
 const {spawn}=require('node:child_process');
 const command=require('node:path').resolve(__dirname,'../../../configurator/native-loader/bench.py');
 let helper,stream,exit,peak=0,total=0;
 const stop=async()=>{
   if(!helper)return;
   helper.stdin.end();helper=null;assert.equal(await exit,0);
   console.log(role,total,'packets from the physical board matched browser WASM. Peak',peak,'µs');
 };
 await page.exposeBinding('checkBoard',async({frame},request)=>{
   assert.equal(frame.url(),site.href);
   if(request===null)return stop();
   if(!helper){
     helper=spawn('python3',['-B',command,role,'panel',round,claim],{stdio:['pipe','pipe','inherit']});
     exit=new Promise(done=>helper.on('exit',done));
     stream=require('node:readline').createInterface({input:helper.stdout})[Symbol.asyncIterator]();
   }
   assert(/^(?:[0-9a-f]{8}){0,60}$/.test(request));
   helper.stdin.write(request+'\n');
   const {value}=await stream.next();
   const packet=Buffer.from(value,'hex');assert.equal(packet.length,1416);
   peak=Math.max(peak,packet.readUInt32LE(4));++total;
   return packet.toString('base64');
 });
 return stop;
}
(async()=>{
 const browser=await chromium.launch({args:['--no-sandbox']});
 let release;
 try{
 for(const [role,width] of bench?[['A',1280],['C',390]]:[['',1280],['',390],['',320]]){
   const page=await browser.newPage({viewport:{width,height:885}});
   if(bench)release=await connect(page,role);
   const errors=[];page.on('pageerror',e=>console.warn(e.message));
   page.on('pageerror',e=>errors.push(e.message));
   page.on('response',r=>{if(r.status()>=400)errors.push(r.url())});
   page.setDefaultTimeout(4500);
   await page.addInitScript(role=>{
     window.sent=[];window.historyMidi=[];window.peak=0;window.ticks=[];
     const start=AudioBufferSourceNode.prototype.start;
     AudioBufferSourceNode.prototype.start=function(...args){
       const data=this.buffer?.getChannelData(0)||[];
       window.peak=Math.max(...data.map(Math.abs),window.peak);return start.apply(this,args);
     };
     const port=n=>({name:'APC Key 25 mk2 MIDI '+n,id:String(n),state:'connected',
       send(data){window.sent.push([n,...data])}});
     window.devices={inputs:new Map([['1',port(1)],['2',port(2)]]),outputs:new Map([['2',port(2)]])};
     Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>window.devices});
     // Exercise the binary Web Serial reader with fragmented USB transfers.
     let controller,program;
     const fake={async open(){
       const {simulator}=await import('./io.js');
       program=await simulator(await (await fetch('instrument.wasm')).arrayBuffer());
       this.readable=new ReadableStream({start(c){controller=c}});
       this.writable=new WritableStream({async write(bytes){
         const text=new TextDecoder().decode(bytes).trim();
         if(text.startsWith('tick')){
           const events=(text.slice(5).match(/../g)||[]).map(h=>parseInt(h,16));
           const reference=program.tick(events);
           const packet=role?Uint8Array.from(atob(await window.checkBoard(text.slice(5))),s=>s.charCodeAt(0)):reference;
           if(!reference.every((b,i)=>i>=4&&i<8||packet[i]===b))throw Error('Live USB response differs from WASM');
           window.ticks.push(events);
           controller.enqueue(packet.slice(0,3));controller.enqueue(packet.slice(3,515));controller.enqueue(packet.slice(515));return;
         }
         if(text==='quiet'&&role)await window.checkBoard(null);
         const reply={id:'MM2 '+(role==='A'?'rp2350':'rp2040')+' 0000000000000001 4d4d0201 1 0',panel:'APC1 48000 512',quiet:'OK'}[text];
         controller.enqueue(new TextEncoder().encode(reply+'\r\n'));
       }});
     },async close(){await program.close()}};
     Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>fake}});
   },role);
   await page.goto(site.href);
   await page.waitForFunction(()=>document.querySelector('#layers').textContent.includes('FM bell'));
   const click=sel=>page.locator(sel).click();
   const surface=n=>click('apc-key-25 [data-note="'+n+'"]');
   const seen=(sel,s)=>page.waitForFunction(([sel,s])=>document.querySelector(sel).textContent.includes(s),[sel,s]);
   const layout=async()=>assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
   await layout();
   await click('#setup > summary');
   await layout();
   for(const roleName of ['standalone','live']){
     const ws=page.locator('a[download][href="apc-'+roleName+'-waveshare-rp2350-usb-c.uf2"]');
     assert(await ws.isVisible());
     if(!role&&width===1280){
       const [download]=await Promise.all([page.waitForEvent('download'),ws.click()]);
       const expected=await fs.readFile(require('node:path').join(__dirname,'../web/standard/usb',await ws.getAttribute('href')));
       assert(expected.equals(await fs.readFile(await download.path())));
       assert(expected.includes('waveshare_rp2350_usb_c'));
       assert.equal(expected.includes('miniMIDI APC WS34641'),roleName==='live');
     }
   }
   await click('#setup > summary');
   await page.evaluate(()=>document.querySelector('apc-key-25').addEventListener('midioutput',e=>window.historyMidi.push([e.detail.cable,...e.detail.bytes])));
   await click('#sound');
   await click('#hold');await page.waitForFunction(()=>window.peak>.01);
   await click('#panic');
   await click('#usb');await seen('#engine',role==='A'?'RP2350':'RP2040');
   await page.evaluate(()=>window.peak=0);
   const key=page.locator('apc-key-25 .key[data-index="12"]');
   await key.focus();await page.keyboard.down('Space');
   await page.waitForFunction(()=>window.peak>.005);
   await page.keyboard.up('Space');
   await surface(24);
   await page.waitForFunction(()=>document.querySelector('#layers').textContent==='FM bell');
   await surface(85);await seen('#hint','MIDI out');
   for(const [i,name] of ['MIDI in','MIDI out','MIDI FX','Audio in','Audio out','Audio FX','Voices','TDM'].entries()){
     await surface(i);await seen('#hint',name);
   }
   await surface(85);await surface(15);await seen('#part','8 notes');
   await surface(65);await surface(24);await surface(35);
   await surface(64);await surface(24);await seen('#layers','Organ');
   await surface(66);await surface(84);await seen('#hint','Pattern C');
   await surface(0);await surface(91);await surface(93);await surface(81);
   await surface(66);await seen('#hint','One slot per column');
   await surface(6);await seen('#hint','Beat 7');
   await surface(66);await seen('#hint','Tap a step');
   await surface(67);await seen('#hint','APC');
   await surface(68);await seen('#hint','returns');
   await surface(69);await seen('#hint','Load');await surface(24);await surface(7);await seen('#hint','Applied');
   await surface(98);await surface(38);await seen('#hint','tempo');
   await click('#nav button:first-child');await seen('#hint','Layer');
   await click('#labels');await click('#labels');
   await click('#midi');
   await page.waitForFunction(()=>window.sent.length>=55);
   assert.equal(await page.inputValue('#keys'),'1');
   assert.equal(await page.inputValue('#panel'),'2');
   await page.evaluate(()=>{
     devices.inputs.get('1').onmidimessage({data:[144,61,100]});
     devices.inputs.get('2').onmidimessage({data:[144,85,127]});
   });
   await seen('#hint','TDM');
   await page.waitForFunction(()=>sent.some(([id,s,n,v])=>id===2&&s===150&&n===7&&v));
   await page.evaluate(()=>devices.inputs.get('1').onmidimessage({data:[128,61,0]}));
   assert((await page.evaluate(()=>historyMidi.length))>60);
   if(!role&&width===1280&&process.env.FW_RESULTS)
     await fs.writeFile(process.env.FW_RESULTS+'/browser-events.json',JSON.stringify(await page.evaluate(()=>ticks)));
   await layout();
   await click('#midi');await click('#usb');await seen('#engine','WASM');
   assert.equal(await page.locator('#error').isVisible(),false);
   if(!role&&process.env.FW_RESULTS)await page.screenshot({path:process.env.FW_RESULTS+'/simulator-'+width+'.png',fullPage:true});
   const ticks=await page.evaluate(()=>window.ticks.length);
   if(!role){
     await page.goto(new URL('?mode=web',site).href);
     await seen('#engine','WASM');
     assert(await page.locator('#usb').isHidden());
     assert(await page.locator('#webHelp').isVisible());
     await click('#midi');await seen('#midiStatus','APC connected');
     await click('#sound');
     await page.evaluate(()=>devices.inputs.get('1').onmidimessage({data:[144,60,100]}));
     await page.waitForFunction(()=>window.peak>.01&&sent.some(([id])=>id===2));
     await page.evaluate(()=>{
       devices.inputs.get('1').onmidimessage({data:[128,60,0]});
       devices.inputs.get('2').onmidimessage({data:[144,85,127]});
     });
     await seen('#hint','MIDI out');
     assert.equal(await page.evaluate(()=>ticks.length),0);
     await surface(6);await seen('#hint','Voices');
     await surface(33);await surface(20);await seen('#layers','Kit');
     const drums=()=>page.locator('apc-key-25 .key[data-drum]').evaluateAll(keys=>keys.map(k=>k.dataset.drum));
     assert.deepEqual((await drums()).slice(12,20),['Kick','Snare','Hat','Rim','Tom','Bell','Wood','Crash']);
     assert.equal(await page.locator('apc-key-25 .key[data-drum][data-lights=""]').count(),0);
     await click('apc-key-25 .up');
     assert.equal((await drums())[12],'Tom');
     await click('apc-key-25 .down');
     await surface(85);await seen('#hint','Layer registers');
     assert.equal((await drums())[12],'Kick');
     const display=()=>page.locator('apc-key-25 .key[data-index="12"]').evaluate(key=>getComputedStyle(key,'::after').display);
     await click('#labels');assert.equal(await display(),'none');
     await click('#labels');assert.notEqual(await display(),'none');
     if(process.env.FW_RESULTS)await page.screenshot({path:process.env.FW_RESULTS+'/kit-'+width+'.png',fullPage:true});
     await surface(20);await seen('#layers','No registers');
     assert.equal((await drums()).length,0);
     await layout();
     assert.equal(await page.locator('#error').isVisible(),false);
     if(process.env.FW_RESULTS)await page.screenshot({path:process.env.FW_RESULTS+'/web-'+width+'.png',fullPage:true});
   }
   await page.locator('.brand').focus();await page.keyboard.press('Enter').catch(()=>{});
   await page.waitForURL(new URL('/minimidi',site).href);
   assert.deepEqual(errors.filter(x=>!x.endsWith('/minimidi')),[]);
   console.log(width,'APC simulator, USB parser, Web MIDI, A/B and all pages OK.',ticks,'packets');
   await page.close();
 }
 }finally{await browser.close();await release?.()}
})().catch(err=>{console.error(err);process.exitCode=1});
