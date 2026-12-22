// Device-free browser checks for the extracted launcher and optional live lab.
const { chromium } = require('playwright');
const { strict:assert } = require('node:assert');
const fs = require('node:fs');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
const {execFileSync}=require('node:child_process');
const root=path.resolve(process.argv[2]);
const verifyActive=()=>{
  if(fs.lstatSync('/tmp/minimidi-watch-20261219/STOP',{throwIfNoEntry:false}))throw Error('STOP');
};
const checkWidths=async(p,widths)=>{
  for (const width of widths) {
    await p.setViewportSize({width,height:820});
    await p.evaluate(()=>document.fonts.ready);
    const clipped=await p.evaluate(()=>Array.from(document.querySelectorAll('body,header,.head,nav,.units114list,.units114list button,.grid,.setup,.buttons114,.intro,.metrics,.cap,.stat,#keys'))
      .filter(el=>el.offsetWidth && el.scrollWidth>el.clientWidth+1).map(el=>el.className || el.tagName));
    assert.deepEqual(clipped,[],String(width));
  }
};
(async()=>{
  verifyActive();
  const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
  try {
    const c=await b.newContext({offline:true,permissions:[]});
    await c.addInitScript(()=>{
      for(const key of ['usb','serial','mediaDevices','requestMIDIAccess'])
        Object.defineProperty(navigator,key,{value:undefined});
      const report=window.meter={starts:[],closed:0,nonzero:false};
      const connect=AudioNode.prototype.connect;
      AudioNode.prototype.connect=function(destination,...args){
        // No physical destination, even when testing the on preference.
        if(destination===this.context.destination)destination=this.context.createAnalyser();
        return connect.call(this,destination,...args);
      };
      const start=OscillatorNode.prototype.start;
      OscillatorNode.prototype.start=function(...args){
        report.starts.push(Math.round(69+12*Math.log2(this.frequency.value/440)));
        return start.apply(this,args);
      };
      const begin=AudioBufferSourceNode.prototype.start;
      AudioBufferSourceNode.prototype.start=function(...args){
        report.nonzero=this.buffer.getChannelData(0).some(v=>Math.abs(v)>.001);
        return begin.apply(this,args);
      };
      const close=AudioContext.prototype.close;
      AudioContext.prototype.close=function(){report.closed++;return close.call(this)};
    });
    const errors=[];
    const p=await c.newPage();p.setDefaultTimeout(4000);
    p.on('pageerror',e=>errors.push(String(e)));
    const home=pathToFileURL(path.join(root,'flash/START.HTM')).href;
    await p.goto(home);
    await checkWidths(p,[320,390,1180]);
    assert.equal(await p.textContent('#sound'),'Enable sound');
    await p.keyboard.press('a');await p.waitForFunction(()=>document.getElementById('status').textContent.includes('D4'));
    assert.deepEqual(await p.evaluate(()=>meter.starts),[]);
    await p.click('#sound');assert.equal(await p.textContent('#sound'),'Mute sound');
    assert.deepEqual(await p.evaluate(()=>meter.starts),[]);
    await p.click('#play');
    assert.deepEqual(await p.evaluate(()=>meter.starts),[62,65,69,72,67,65,69,62]);
    await p.click('#sound');assert.equal(await p.evaluate(()=>meter.closed),1);
    await p.click('#sound');await p.reload();
    assert.equal(await p.textContent('#sound'),'Mute sound');
    assert.deepEqual(await p.evaluate(()=>meter.starts),[]);
    await p.keyboard.press('g');assert.deepEqual(await p.evaluate(()=>meter.starts),[72]);
    await p.keyboard.press('Escape');
    await p.click('a[href="RECOVER.TXT"]');
    assert.match(await p.textContent('body'),/BOOTSEL/);
    await p.goto(pathToFileURL(path.join(root,'card/START.HTM')).href);
    assert.match(await p.textContent('body'),/SIMCARD/);
    console.log('Offline Chromium · flash phrase and keys, opt-in, mute, reload, recovery and synthetic marker passed');
    if(process.argv[3]){
      verifyActive();
      await c.setOffline(false);
      await p.goto(process.argv[3]+'/#drives');
      await p.waitForSelector('#flash114');
      assert.equal(await p.getAttribute('.brand','href'),'/minimidi');
      await checkWidths(p,[320,360,390,540,650,840,851,970,1010,1030,1160,1321,1440]);
      const value=()=>p.textContent('#hex114');
      await p.click('#last114');assert.match(await value(),/^07 14 21 2E/);
      const old=await value();await p.click('#write114');
      assert.equal(await value(),old);assert.match(await p.textContent('#message114'),/07\/27\/00/);
      await p.click('#eject114');assert.equal(await p.textContent('#sizeCard'),'Ejected');
      await p.click('#flash114');assert.match(await value(),/^EB 3C 90/);
      await p.click('#eject114');await p.click('#card114');await p.click('#eject114');
      assert.equal(await p.textContent('#sizeFlash'),'Ejected');
      assert.equal(await p.textContent('#sizeCard'),'416 KiB');
      await p.click('#mode114 label:last-child input');
      assert.equal(await p.textContent('#sizeCard'),'Absent');
      assert.equal(await p.textContent('#sizeFlash'),'384 KiB');
      await p.click('#sound');await p.click('#audition');
      assert.equal(await p.evaluate(()=>meter.nonzero),true);await p.click('#sound');
      const [d]=await Promise.all([p.waitForEvent('download'),p.click('#launcherZip')]);
      const zip=await d.path();
      execFileSync('python3',['-B','-c',`import sys,zipfile,pathlib
with zipfile.ZipFile(sys.argv[1]) as z:
  for name in ['START.HTM','VERSION.TXT','RECOVER.TXT']:
    assert z.read('MMLAUNCH/'+name)==(pathlib.Path(sys.argv[2])/'flash'/name).read_bytes()`,zip,root]);
      console.log('Live #drives · both disks, eject, missing, outside partition, write protect, preview, ZIP parity and 13 widths passed');
    }
    assert.deepEqual(errors,[]);
  } finally {await b.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
