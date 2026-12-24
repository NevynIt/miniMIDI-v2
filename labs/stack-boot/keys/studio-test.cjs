const {chromium}=require('playwright'),assert=require('node:assert/strict');
(async()=>{
 const browser=await chromium.launch({args:['--no-sandbox','--mute-audio']});
 try{
 for(const name of ['Studio','Classic']){
 const p=await browser.newPage();
 p.setDefaultTimeout(5000);
 p.on('pageerror',err=>console.log('Page error',err.message));
 await p.addInitScript(()=>{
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
 await p.goto(process.env.STUDIO_URL ? process.env.STUDIO_URL+(name==='Studio'?'':name+'.html') : 'file://'+process.cwd()+'/build/Studio-Live/'+name+'.html');
 if(name=='Studio'){
   await p.waitForFunction(()=>document.querySelector('#x-board')?.onclick);
   await p.locator('nav').getByText('Ports',{exact:true}).click();
   await p.locator('#x-board-box summary').click();
   await p.locator('#x-board').click();
   await p.waitForFunction(()=>document.querySelector('#x-board-log').textContent=='Live state');
   await p.locator('#x-board').click();
   await p.waitForFunction(()=>closedPorts==1);
   console.log(name,'Live remote',await p.evaluate(()=>tx));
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
