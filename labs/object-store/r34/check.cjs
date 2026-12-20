// Offline QA: page identity, navigation, edit persistence and linked APC asset.
const { chromium } = require('playwright');
const { pathToFileURL } = require('url');
const assert = require('node:assert/strict');
(async()=>{
 const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
 try{
 const context=await browser.newContext({offline:true,permissions:[]});
 await context.addInitScript(()=>{
  for(const name of ['AudioContext','webkitAudioContext','Audio','RTCPeerConnection'])
    Object.defineProperty(window,name,{value:undefined});
  for(const name of ['mediaDevices','serial','usb','requestMIDIAccess'])
    Object.defineProperty(navigator,name,{value:undefined});
  HTMLMediaElement.prototype.play=()=>Promise.reject(Error('disabled'));
 });
 const p=await context.newPage();
 p.setDefaultTimeout(3000);
 const errors=[];
 p.on('pageerror',e=>errors.push(e.message));
 for(const path of process.argv.slice(2)){
  const start=Date.now();
  await p.goto(pathToFileURL(path).href);
  console.log(await p.title(), Date.now()-start,'ms local file');
  await p.locator('a[href="#lua"]').click();
  const code=p.getByLabel('Lua score');
  await code.fill('-- silent R34 draft');
  await p.getByRole('link',{name:'Sequencer',exact:true}).click();
  await p.locator('#sequencer').waitFor({state:'visible'});
  await p.locator('a[href="#lua"]').click();
  assert.equal(await code.inputValue(),'-- silent R34 draft');
  if ((await p.title()) === 'miniMIDI USB v2') {
   await p.getByText('Quiet Lua example',{exact:true}).click();
   await p.locator('#quiet-score').waitFor({state:'visible'});
   const fs=require('node:fs');
   assert.equal(await p.locator('#quiet-score').textContent(),fs.readFileSync(require('node:path').join(require('node:path').dirname(path),'QUIET.LUA'),'utf8'));
   assert.equal(await code.inputValue(),'-- silent R34 draft');
  }
  const popup=context.waitForEvent('page',{timeout:3000});
  await p.locator('a[href="APC.HTM"]').click();
  const asset=await popup;
  await asset.waitForLoadState();
  assert.match(await asset.title(),/APC/i);
  await asset.close();
 }
 assert.deepEqual(errors,[]);
 console.log('Offline interactions passed');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
