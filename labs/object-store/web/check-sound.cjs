// Direct web acceptance test. Mute the browser, disable audio devices and
// meter a disconnected graph. All navigation stays in the test context.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {execFileSync}=require('node:child_process');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
process.chdir(__dirname);

const origin='https://lab.invalid';
const prefix=origin+'/minimidi/object-store/';
const gallery=origin+'/gallery/';
const local=process.argv[2]||'http://127.0.0.1:8105';
const cases=['streams','studio','saves','restore','drives','bank','media'];
const renders=JSON.parse(fs.readFileSync('../r91/results.json')).trials;

function meter(){
  for(const name of ['mediaDevices','usb','serial','requestMIDIAccess'])
    Object.defineProperty(navigator,name,{value:undefined});
  HTMLMediaElement.prototype.play=()=>Promise.reject(Error('Media disabled'));
  const proto=AudioBufferSourceNode.prototype;
  const start=proto.start,stop=proto.stop;
  const connect=AudioNode.prototype.connect,disconnect=AudioNode.prototype.disconnect;
  const log=window.testOutput={starts:0,ends:0,routes:0,muted:true};
  AudioNode.prototype.connect=function(destination,...args){
    if(destination===this.context.destination){
      log.routes++;
      log.master=this;
      log.muted=false;
      destination=this.context.createAnalyser();
    }
    return connect.call(this,destination,...args);
  };
  AudioNode.prototype.disconnect=function(...args){
    if(this===log.master)log.muted=this.gain.value===0;
    return disconnect.apply(this,args);
  };
  proto.start=function(...args){
    log.starts++;
    log.samples=this.buffer.getChannelData(0).slice();
    log.right=this.buffer.numberOfChannels===2?this.buffer.getChannelData(1).slice():null;
    log.rate=this.buffer.sampleRate;
    return start.apply(this,args);
  };
  proto.stop=function(...args){
    log.ends++;
    return stop.apply(this,args);
  };
}

function galleryPage(relative){
  return execFileSync('python3',['-B','-c',[
    'import sys',
    'from pathlib import Path',
    'sys.path.insert(0,"../../../docs/showcase")',
    'from navigation import link_home',
    'print(link_home(Path(sys.argv[1]),Path("../../../docs/showcase/demos/object-store/index.html").read_text()))'
  ].join('\n'),relative],{maxBuffer:5<<20});
}

(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
  try{
    const context=await browser.newContext({viewport:{width:1280,height:840}});
    const p=await context.newPage();
    p.setDefaultTimeout(4500);
    const errors=[];
    p.on('pageerror',e=>errors.push(e.message));
    p.on('console',m=>{if(m.type()==='error')errors.push(m.text())});
    await context.addInitScript(meter);
    await context.route('**/*',async r=>{
      const url=r.request().url();
      if([prefix,prefix+'mark.svg'].includes(url)){
        const asset=url.slice(prefix.length),response=await p.request.get(local+'/'+asset);
        assert.equal(response.status(),200);
        assert.equal((await response.body()).equals(fs.readFileSync(asset||'build/index.html')),true);
        return r.fulfill({response});
      }
      if([origin+'/minimidi',gallery].includes(url))
        return r.fulfill({contentType:'text/html',body:'Experiment menu'});
      if(url===gallery+'object-store/'||url===gallery+'deep/object-store/')
        return r.fulfill({contentType:'text/html',body:galleryPage(url.slice(gallery.length)+'index.html')});
      if(url.startsWith(gallery)&&url.endsWith('mark.svg'))
        return r.fulfill({contentType:'image/svg+xml',body:fs.readFileSync('mark.svg')});
      if(url.startsWith('file:')||url.startsWith('blob:'))return r.continue();
      errors.push(url);return r.abort();
    });
    const byName=name=>p.getByRole('button',{name,exact:true});
    const numbers=()=>p.evaluate(()=>{
      const {routes,starts,ends,muted}=window.testOutput;
      return [routes,starts,ends,muted];
    });
    async function initial(on=false){
      await p.waitForSelector('#listenTitle:visible, #listenPick:visible');
      await byName(on?'Mute sound':'Enable sound').waitFor();
      assert.equal(await p.getAttribute('#sound','aria-pressed'),String(on));
      assert.equal(await byName('Play preview').isEnabled(),on);
      assert.deepEqual(await numbers(),[0,0,0,true]);
    }
    async function enable(){
      const before=await numbers();
      await byName('Enable sound').press('Enter');
      await byName('Mute sound').waitFor();
      await p.waitForSelector('#audition:enabled');
      assert.equal(await p.getAttribute('#sound','aria-pressed'),'true');
      assert.equal((await numbers())[1],before[1]); // permission never starts playback
    }
    async function mute(){
      const before=await numbers();
      await byName('Mute sound').press('Space');
      assert.deepEqual(await numbers(),[before[0],before[1],before[1],true]);
      assert(await byName('Enable sound').isVisible());
      assert(await byName('Play preview').isDisabled());
    }
    async function play(expected){
      const before=await numbers();
      await byName('Play preview').click();
      await byName('Stop preview').waitFor();
      assert.equal((await numbers())[1],before[1]+1);
      const measured=await p.evaluate(async()=>{
        const {samples,rate}=window.testOutput;
        const pcm=new Int16Array(samples.length);
        let peak=0;
        for(let i=0;i<samples.length;i++){
          peak=Math.max(peak,Math.abs(samples[i]));
          pcm[i]=Math.round(32768*samples[i]);
        }
        const digest=await crypto.subtle.digest('SHA-256',pcm.buffer);
        const sha=Array.from(new Uint8Array(digest),n=>n.toString(16).padStart(2,'0')).join('');
        return {peak,sha,frames:samples.length,rate};
      });
      assert(measured.peak>0&&measured.peak<1);
      assert.equal(measured.rate,48000);
      if(expected)assert.equal(measured.sha,expected);
      return measured;
    }
    async function home(target,part){
      const link=p.getByRole('link',{name:'miniMIDI Labs index'});
      assert.equal(await link.count(),1);
      assert.equal(await link.locator('img').count(),1);
      assert.equal(await link.locator('strong').innerText(),'miniMIDI');
      if(part==='keyboard')await link.press('Enter');
      else await link.locator(part).click();
      await p.waitForURL(target);
    }
    async function size(width){
      await p.setViewportSize({width,height:840});
      await p.evaluate(()=>document.fonts.ready);
      assert.deepEqual(await p.evaluate(()=>Array.from(document.querySelectorAll(
        'body,header,.head,.headActions,nav,#listen,.listenSource,.listenTime'))
        .filter(el=>el.clientWidth&&el.scrollWidth>el.clientWidth+1)
        .map(el=>el.id||el.className||el.tagName)),[],String(width));
    }
    for(const id of cases){
      await p.goto(prefix+'#'+id);
      await initial();
      await enable();
      for(const width of [320,375,390,540,640,730,768,850,851,940,1024,1161,1211,1280,1361,1440,1920])await size(width);
      if(id==='media'){
        for(const provider of [1,0]){
          await p.check('#volume138 [value="'+provider+'"]');
          await play('b578aaa307b57785e87ef21056df964fe759c52d142b003bc7cfd0c8c586a51a');
          const stereo=await p.evaluate(async()=>{
            const {samples,right}=window.testOutput;
            const both=Int16Array.from({length:2*samples.length},(_,i)=>(i%2?right:samples)[i>>1]*32768);
            const bytes=await crypto.subtle.digest('SHA-256',both.buffer);
            return Array.from(new Uint8Array(bytes),b=>b.toString(16).padStart(2,'0')).join('');
          });
          assert.equal(stereo,'4e76f01840688ff08b5697658991462e467bbf9192ad2baeb9bfc4ef7f852d48');
        }
        for(const patch of [0,1,2,3,4,5]){
          await p.selectOption('#patch140',{index:patch});
          await p.click('#cue140');
          const rendered=await play();
          assert.equal(rendered.frames,192000);
          await byName('Stop preview').click();
        }
      }else if(id==='drives'){
        const expected=[['df012e12'],['4202e0c8'],['8626e3cc','58859586'],['797cefe1','707ad319']];
        for(let i=0;i<4;i++){
          await p.selectOption('#listenPick',String(i+1));
          const result=await play();
          assert.equal(result.frames,96000);
          const hashes=await p.evaluate(()=>{
            const {samples,right}=window.testOutput;
            return (right?[samples,right]:[samples]).map(s=>{
              let v=-1;
              for(const x of s){
                v^=(x*32768)&65535;
                for(let j=0;j<16;j++)v=(v>>>1)^((v&1)?0xedb88320:0);
              }
              return ((~v)>>>0).toString(16).padStart(8,'0');
            });
          });
          assert.deepEqual(hashes,expected[i]);
          await byName('Stop preview').click();
        }
        for(const [id,max] of [[1,'48.610 ms'],[0,'67.321 ms']]){
          await p.check('#source121 [value="'+id+'"]');
          await p.locator('#read121').press('Home');
          assert.equal(await p.inputValue('#read121'),'1');
          await p.click('#peak121');
          assert.equal(await p.textContent('#ms121'),max);
        }
        await p.selectOption('#listenPick','0');
        await play();
        console.log('R121 both traces and four R115 PCM checks passed.');
      }else await play(id==='bank'?'801915ef3a9c7194d3661f2c796f3f0aa8026597496d167b938984111c4363b9':undefined);
      await mute();
      await home(origin+'/minimidi','keyboard');
    }
    console.log('Direct links, opt-in, immediate mute and keyboard return passed on seven views at 17 widths.');
    // Two independent pages on the same origin. Only the explicit choice is
    // shared. Check the actual key, including invalid values and removal.
    const peer=await context.newPage();
    peer.on('pageerror',e=>errors.push(e.message));
    const stored=()=>peer.evaluate(()=>localStorage.getItem('minimidi.sound'));
    const peerButton=name=>peer.getByRole('button',{name,exact:true});
    await peer.goto(gallery+'object-store/#restore');
    assert.equal(await stored(),'off');
    await peer.evaluate(()=>localStorage.setItem('minimidi.sound','ON'));
    await p.goto(prefix+'#saves');await initial();
    assert.equal(await stored(),'ON');
    await enable();await peerButton('Mute sound').waitFor();
    assert.equal(await stored(),'on');
    await p.reload();await initial(true);
    await p.fill('#saveName','TAB DRAFT');
    await play(renders.yesterday.sha256[0]);
    await peerButton('Mute sound').click();await byName('Enable sound').waitFor();
    assert.deepEqual(await numbers(),[1,1,1,true]);
    assert.equal(await stored(),'off');
    await peerButton('Enable sound').click();await byName('Mute sound').waitFor();
    assert.deepEqual(await numbers(),[1,1,1,true]);
    assert.equal(await p.inputValue('#saveName'),'TAB DRAFT');
    await peerButton('Play preview').click();
    await mute();await peerButton('Enable sound').waitFor();
    assert.equal(await stored(),'off');
    assert.deepEqual(await peer.evaluate(()=>{
      const {starts,ends,muted}=window.testOutput;
      return [starts,ends,muted];
    }),[1,1,true]);
    await peer.close();
    await p.reload();await initial();
    // A same-page storage write produces no storage event here. Simulate
    // restoration from the back/forward cache to exercise pageshow alone.
    await p.evaluate(()=>{
      localStorage.setItem('minimidi.sound','on');
      window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}));
    });
    await initial(true);
    await play(renders.yesterday.sha256[0]);
    await p.evaluate(()=>{
      localStorage.removeItem('minimidi.sound');
      window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}));
    });
    assert.deepEqual(await numbers(),[1,1,1,true]);
    assert(await byName('Enable sound').isVisible());
    await home(origin+'/minimidi','keyboard');
    console.log('Shared preference passed both directions, reload, invalid values, pageshow, no autoplay and draft preservation.');
    await p.goto(prefix);
    await initial();await enable();
    const stable=await play();
    await p.waitForSelector('#sdView.playing');
    for(let i=0;i<30&&Number(await p.inputValue('#position'))<2;i++)await p.waitForTimeout(20);
    assert(Number(await p.inputValue('#position'))>1);
    await p.click('#challenge');
    assert(await byName('Play preview').isEnabled());
    assert.notEqual((await play()).sha,stable.sha);
    await p.click('#linkUSB');
    await p.waitForSelector('#files button');
    assert.equal((await numbers())[1],(await numbers())[2]);
    assert.equal((await play()).frames,12*48000);
    await p.selectOption('#listenPick','1');
    const midi=await play();
    assert.equal(midi.frames,24*128*48);
    for(const fault of ['1','2','3']){
      await p.selectOption('#fault',fault);
      await p.waitForSelector('#audition:enabled');
      assert.equal(await p.innerText('#listenTitle'),'MIDI test');
      const result=await play();
      if(fault==='1')assert.equal(result.frames,10*128*48);
    }
    await p.click('#usbReset');
    await p.waitForSelector('#files button');
    await p.click('#versions label:first-child');
    await p.waitForSelector('#files button');
    await p.selectOption('#listenPick','0');
    assert.equal((await play()).frames,12*48000);
    await p.click('#files button:first-child');
    await p.waitForSelector('#inspect[open]');
    assert.equal((await numbers())[1],(await numbers())[2]);
    await p.keyboard.press('Escape');
    console.log('SD trace changes, Afterglow, both kits, MIDI on all drive faults and dialog stop passed.');
    await p.click('#linkSaves');
    await p.waitForSelector('#preview:enabled');
    await p.fill('#saveName','MY DRAFT');
    await play(renders.yesterday.sha256[0]);
    await p.locator('#level').press('Home');
    assert(await byName('Play preview').isDisabled());
    await p.locator('#level').evaluate(element=>{
      element.value=72;element.dispatchEvent(new Event('input',{bubbles:true}));
    });
    await play(renders.yesterday.sha256[1]);
    await mute();
    assert.equal(await p.inputValue('#saveName'),'MY DRAFT');
    assert.equal(await p.innerText('#editState'),'Unsaved');
    await p.click('#linkRestore');
    await p.waitForSelector('#accept91:enabled');
    await enable();
    await play(renders.daybreak.sha256[1]);
    await p.selectOption('#listenPick','1');
    await play(renders.full.sha256[1]);
    await p.selectOption('#listenPick','0');
    await p.selectOption('#lane091','1');await p.check('#share91');
    const draft=async()=>p.evaluate(()=>[document.getElementById('write91').textContent,
      document.getElementById('diff91').textContent,document.getElementById('accept91').textContent]);
    const pending=await draft();
    await p.selectOption('#listenPick',{label:'After apply'});
    await play(renders.selective.sha256[1]);
    assert.deepEqual(await draft(),pending);
    await p.click('#accept91');
    await play(renders.selective.sha256[1]);
    await mute();
    assert.equal(await p.inputValue('#lane091'),'1');
    assert.equal(await p.isChecked('#share91'),true);
    await p.click('#full91');await enable();
    await p.selectOption('#listenPick',{label:'After apply'});
    await play(renders.full.sha256[1]);
    await p.click('#accept91');
    await play(renders.full.sha256[1]);
    await p.click('#linkSaves');
    assert.equal(await p.inputValue('#saveName'),'MY DRAFT');
    await home(origin+'/minimidi','img');
    console.log('Working edits, snapshot, full and shared-channel restore match digital references. Draft survived.');
    for(const sub of ['object-store/','deep/object-store/']){
      const remembered=sub==='object-store/';
      await p.goto(gallery+sub+'#restore');await initial(remembered);
      if(!remembered)await enable();
      await play(renders.daybreak.sha256[1]);await mute();
      await home(gallery,sub.startsWith('deep')?'keyboard':'strong');
    }
    await p.context().setOffline(true);
    await p.goto(pathToFileURL(path.resolve('build/Object-Store.html')).href+'#saves');
    await initial();await enable();await play(renders.yesterday.sha256[0]);await mute();
    assert.equal(await p.getAttribute('.brand','href'),'https://ai.dweomyr.it/minimidi');
    await p.addInitScript(()=>Object.defineProperty(window,'localStorage',{
      get(){throw new DOMException('Storage blocked','SecurityError')}
    }));
    await p.reload();await initial();await enable();await play(renders.yesterday.sha256[0]);await mute();
    console.log('Blocked storage kept the toggle usable in memory.');
    assert.deepEqual(errors,[]);
    console.log('Gallery menu at both depths, wordmark click and standalone offline playback passed.');
  }finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
