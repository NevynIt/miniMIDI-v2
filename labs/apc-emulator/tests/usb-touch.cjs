// Drive the physical touch event path in mobile Chromium. Measure the digital
// onset at the AudioContext, independently of the player's own timing display.
const {chromium,devices}=require('playwright');
const assert=require('node:assert/strict');
const site=new URL('standard/usb/?mode=web',process.env.APC_URL||'http://127.0.0.1:8103/');
(async()=>{
 // Use Chromium's virtual output clock to isolate the page from sound
 // server startup. AudioBufferSource still plays into the real Web Audio graph.
 const browser=await chromium.launch({args:['--no-sandbox','--disable-audio-output']});
 try{
   const page=await browser.newPage({...devices['Pixel 5']});
   const cdp=await page.context().newCDPSession(page);
   const errors=[],requests=[];
   page.on('pageerror',e=>errors.push(e.message));
   page.on('request',r=>requests.push(r.url()));
   await page.addInitScript(()=>{
     const log=window.probe={starts:[],touches:[],instances:0};
     // Stress a long first-touch timer deferral without blocking user input,
     // Web Audio or event delivery. Keep real timers for the first two trials.
     let deferUntil=0;
     const timer=window.setTimeout;
     window.setTimeout=(fn,ms=0,...args)=>timer(fn,Math.max(ms,deferUntil-performance.now()),...args);
     const instantiate=WebAssembly.instantiate;
     WebAssembly.instantiate=function(...args){
       log.instances++;return instantiate.apply(this,args);
     };
     window.addEventListener('pointerdown',e=>{
       if(e.composedPath().some(el=>el.classList?.contains('key')))
         log.touches.push({at:performance.now(),index:log.starts.length});
       if(log.touches.length===6)deferUntil=performance.now()+450;
     },true);
     const start=AudioBufferSourceNode.prototype.start;
     AudioBufferSourceNode.prototype.start=function(when,...args){
       window.testAudio=this.context;
       const at=performance.now(),now=this.context.currentTime;
       const first=this.buffer.getChannelData(0).findIndex(x=>Math.abs(x)>.001);
       log.starts.push({at,when,end:when+this.buffer.duration,
         onset:first<0?null:at+1000*(Math.max(0,when-now)+first/this.buffer.sampleRate)});
       return start.call(this,when,...args);
     };
   });
   await page.goto(site.href);
   await page.waitForFunction(()=>document.querySelector('#layers').textContent.includes('FM'));
   const sound=page.locator('#sound');
   // The page clock must already be well ahead when the audio clock starts.
   await page.waitForTimeout(600);
   await sound.tap();
   const key=async id=>{
     const loc=page.locator('apc-key-25 .key[data-index="'+id+'"]');
     await loc.scrollIntoViewIfNeeded();
     const b=await loc.boundingBox();
     return {id,x:b.x+.5*b.width,y:b.y+.85*b.height};
   };
   const a=await key(12),b=await key(16);
   const input=(type,...touchPoints)=>cdp.send('Input.dispatchTouchEvent',{type,touchPoints});
   const wait=ms=>page.waitForTimeout(ms);
   const quiet=()=>wait(240);
   const n=requests.length;
   await input('touchStart',a);
   await wait(180);
   await input('touchEnd');
   await quiet();
   assert(await page.evaluate(()=>probe.starts.some(s=>s.onset!==null)),
     'The first key after Enable sound never reached the audio output');
   for(let i=0;i<3;i++){
     await input('touchStart',a);await wait(180);
     await input('touchStart',a,b);await wait(100);
     await input('touchEnd',b);await wait(80);
     await input('touchEnd');await quiet();
   }
   const {touches,starts,instances}=await page.evaluate(()=>probe);
   assert.equal(touches.length,7);
   assert.equal(instances,1);
   const idleGaps=starts.slice(touches[1].index).map((s,i)=>s.when-starts[touches[1].index+i-1].end);
   assert(Math.max(...idleGaps)<.045,'Touch interrupted the audio stream');
   assert.equal(requests.length,n,'Playing caused a network request');
   const ms=touches.map(({index,at},i)=>{
     const next=starts.slice(index,touches[i+1]?.index).find(s=>s.onset!==null);
     assert(next,'no audio for touch '+i);
     return Math.round(next.onset-at);
   });
   const first=ms.filter((_,i)=>!i||i%2),added=ms.filter((_,i)=>i&&!(i%2));
   console.log('Touch to next non-silent block in ms. First keys',first,'overlapping keys',added);
   assert(first.every(t=>t<60),'Delayed first key');
   assert(added.every(t=>t<60),'Delayed overlapping key');
   assert(!starts.slice(-4).some(s=>s.onset!==null),'Notes left sounding after release');
   for(const id of ['firstKey','addedKey']){
     const timing=await page.locator('#'+id+' td').allTextContents();
     const [wait,render,queue,total]=timing.map(Number);
     assert(total<60&&Math.abs(total-wait-render-queue)<.3,timing);
   }
   await page.locator('#info summary').tap();
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
   if(process.env.FW_RESULTS)
     await page.locator('#info').screenshot({path:process.env.FW_RESULTS+'/touch.png'});
   await page.locator('#info summary').tap();

   // Preserve the note if press and release arrive in the same event loop turn.
   const before=await page.evaluate(()=>{
     const i=probe.starts.length;
     const key=document.querySelector('#apc').shadowRoot.querySelector('.key[data-index="12"]');
     key.click();
     return i;
   });
   await quiet();
   assert(await page.evaluate(i=>probe.starts.slice(i).some(s=>s.onset!==null),before),'short tap lost');
   assert(await page.evaluate(()=>probe.starts.slice(-4).every(s=>s.onset===null)),'short tap stuck');

   // Re-enter the audio clock after the wall clock has advanced.
   await page.evaluate(()=>testAudio.suspend());
   await wait(500);
   await page.evaluate(()=>testAudio.resume());
   const resumedKey=await key(12);
   await input('touchStart',resumedKey);await wait(140);await input('touchEnd');
   await quiet();
   const resumed=await page.evaluate(()=>{
     const {index,at}=probe.touches.at(-1);
     return probe.starts.slice(index).find(s=>s.onset!==null)?.onset-at;
   });
   console.log('After resume',Math.round(resumed),'ms');
   assert(resumed>=0&&resumed<60,'Delayed first key after resume');
   // With Sustain held, even a same-turn key tap must keep ringing after release.
   for(const note of [33,20])await page.locator('apc-key-25 [data-note="'+note+'"]').tap();
   await page.waitForFunction(()=>document.querySelector('#layers').textContent==='Kit');
   const pedal=page.locator('apc-key-25 .sustain');
   await pedal.scrollIntoViewIfNeeded();
   const box=await pedal.boundingBox();
   await input('touchStart',{id:31,x:box.x+box.width/2,y:box.y+box.height/2});
   const crash=()=>page.evaluate(()=>{
     const root=document.querySelector('#apc').shadowRoot;
     root.querySelector('.key[data-drum="Crash"]').click();
   });
   await crash();await wait(140);
   const ringing=()=>page.evaluate(()=>probe.starts.slice(-4).every(s=>s.onset!==null));
   const stopped=()=>page.evaluate(()=>probe.starts.slice(-4).every(s=>s.onset===null));
   assert(await ringing(),'short crash lost while Sustain was down');
   await input('touchEnd');await wait(100);
   assert(await stopped(),'crash continued after Sustain was released');
   await crash();await wait(100);
   assert(await stopped(),'short crash held without Sustain');
   assert.equal(await page.evaluate(()=>probe.instances),1);
   console.log('Touch Sustain holds a tapped crash until release with a single WASM instance');
   assert.deepEqual(errors,[]);
 }finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
