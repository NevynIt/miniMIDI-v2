const {chromium}=require('playwright'),assert=require('node:assert/strict');
(async()=>{
 const browser=await chromium.launch({args:['--no-sandbox','--mute-audio']});
 try{
 for(const name of ['Studio','Classic']){
 const p=await browser.newPage();
 p.setDefaultTimeout(5000);
 p.on('pageerror',err=>console.log('Page error',err.message));
 await p.addInitScript(()=>{
   window.audioStarts=0;
   window.AudioContext=new Proxy(AudioContext,{construct(t,args){audioStarts++;return new t(...args)}});
   window.tx=[]; window.vid=0xf00d;window.closedPorts=0;
   Object.defineProperty(navigator,'serial',{value:{requestPort:async(...args)=>{
     if(args.length)throw Error('port filter');
     let c;
     return {getInfo:()=>({usbVendorId:vid,usbProductId:0x180}),open:async()=>{},setSignals:async()=>{},close:async()=>{closedPorts++},
       readable:new ReadableStream({start(x){c=x}}),
       writable:new WritableStream({write(b){
         const s=new TextDecoder().decode(b).trim();tx.push(s);
         const reply=s=='id'?'Waveshare-34641 0123456789ABCDEF Live 1.5 UAC2 MIDI Lua':s=='state'?'Live state':s=='lua'?'Lua 5.4\r\nlua> ':s=='=21*2'?'42\r\nlua> ':'ready';
         const bytes=new TextEncoder().encode(reply+'\r\n');c.enqueue(bytes.slice(0,3));c.enqueue(bytes.slice(3));
       }})};
   }}})
 });
 await p.goto(process.env.STUDIO_URL ? process.env.STUDIO_URL+(name==='Classic'?'':name+'.html') : 'file://'+process.cwd()+'/build/Studio-Live/'+name+'.html');
 if(name=='Studio'){
   await p.waitForFunction(()=>document.querySelector('#x-board')?.onclick);
   await p.locator('nav').getByText('Ports',{exact:true}).click();
   await p.locator('#x-board-box summary').click();
   await p.locator('#x-board').click();
   await p.waitForFunction(()=>document.querySelector('#x-board-log').textContent=='Live state');
   await p.locator('#x-board').click();
   await p.waitForFunction(()=>closedPorts==1);
   console.log(name,'Live remote',await p.evaluate(()=>tx));
 }else{
   for(const width of [390,1280]){
     await p.setViewportSize({width,height:800});
     for(const id of ['#plug','#simulate'])await p.locator(id).click({trial:true});
   }
   await p.locator('#plug').click();
   await p.getByText('Test C4 on Pico').click();
   await p.waitForFunction(()=>tx.length>=4);
   assert.deepEqual(await p.evaluate(()=>tx),['id','state','lua return note(1,60,55)','lua return note(1,60,0)']);
   assert.equal(await p.evaluate(()=>audioStarts),0);
   await p.locator('dialog').getByText('Disconnect',{exact:true}).click();
   await p.waitForFunction(()=>closedPorts==1);
   console.log('Connect and simulate visible, hardware note and release, zero browser audio contexts');
 }
 await p.evaluate(n=>{window.vid=0x1234;window.tx=[];document.querySelector(n=='Studio'?'#x-board':'#plug').click()},name);
 await p.waitForSelector('dialog[open]');
 assert.deepEqual(await p.evaluate(()=>tx),[]);
 await p.locator('dialog').getByRole('button',{name:'lua',exact:true}).click();
 await p.fill('dialog input','=21*2');await p.press('dialog input','Enter');
 await p.waitForFunction(()=>document.querySelector('dialog pre').textContent.includes('42'));
 await p.locator('dialog').getByText('Disconnect',{exact:true}).click();
 await p.waitForSelector('dialog[open]',{state:'detached'});
 assert.deepEqual(await p.evaluate(()=>tx),['lua','=21*2']);
 console.log(name,'unknown VID accepted, no auto commands, fragmented Lua prompt, reply and disconnect passed');
 await p.close();
 }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)});
