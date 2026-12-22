// Drive c687c5a's unmodified HTML. Only fake browser input and the clock.
// Audio is never enabled, nor is a physical MIDI port opened.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const {execFileSync}=require('node:child_process');
(async()=>{
  const browser=await chromium.launch({args:['--mute-audio']});
  try {
    const page=await browser.newPage();
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    await page.addInitScript(()=>{
      window.time=0;
      Object.defineProperty(performance,'now',{value:()=>window.time});
      const kb={id:'keyboard',name:'Simulated',state:'connected'};
      Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>({
        inputs:new Map([[kb.id,kb]]),outputs:new Map()
      })});
      window.pushBytes=data=>kb.onmidimessage({data:new Uint8Array(data)});
    });
    await page.goto(pathToFileURL('../web/index.html').href);
    await page.click('#wm');
    await page.waitForSelector('#wmirror');
    const {inputs,views}=await page.evaluate(()=>{
      const inputs=[],views=[];
      const q=sel=>document.querySelector(sel);
      const add=(op,a=0,b=0,c=0)=>inputs.push([window.time*48,op,a,b,c].join(' '));
      function check(){
        const names='C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ');
        const strike=q('#wstrike').textContent.split(' · ');
        let last=[0,0,0];
        if(strike[0]) {
          const n=Array.from({length:128},(_,i)=>names[i%12]+(Math.floor(i/12)-1)).indexOf(strike[0]);
          last=[n,+strike[2].slice(4),+strike[1].slice(3)-1];
        }
        const pedals=['sustain','modifier','middle'].map(name=>+q('#w'+name).classList.contains('on'));
        const visible=keys.map((b,i)=>{
          const color=b.style.getPropertyValue('--lamp');
          const state=lamps[i].getAttribute('data-midi');
          if(state!==b.getAttribute('data-midi')) throw Error('Keybed disagrees with overview');
          return (color==='transparent'?'0':parseInt(color.slice(1),16).toString(16))+'.'+
            (state==='held'?1:state==='sustain'?2:0);
        });
        add('V');views.push(['V',...last,...pedals,...visible].join(' '));
      }
      const event=(s,n,v)=>{ add('I',s,n,v);window.pushBytes([s,n,v]);check(); };
      const down=(n,ch=0)=>event(144+ch,n,103);
      const up=(n,ch=0)=>event(128+ch,n,40);
      const tap=n=>{down(n);up(n);};
      const cc=(n,v)=>event(176,n,v);
      const reset=()=>{add('R');window.wrapReset();check();};
      const toggle=name=>q('#wrap [name="'+name+'"]').click();
      q('[name=pedals]').value='3';
      q('[name=pedals]').dispatchEvent(new Event('change',{bubbles:true}));
      toggle('lights');
      const keys=[...document.querySelectorAll('.piano button')];
      const lamps=[...document.querySelectorAll('#wscope [data-note]')].sort((a,b)=>a.dataset.note-b.dataset.note);
      add('P',21,88,3);
      check();down(21);down(108);down(60,4);down(60,15);up(60,4);
      cc(64,127);event(159,60,0);up(21);cc(66,80);cc(66,0);
      cc(67,127);tap(23);down(83);tap(90);up(83);up(108);
      down(65);cc(64,0);up(65);down(22);tap(43);up(22);
      down(73);tap(98);up(73);down(107);tap(103);up(107);
      down(108);tap(102);tap(85);up(108);
      tap(101);tap(38);tap(101);
      down(98);window.time+=450;cc(1,0);tap(60);up(98);reset();
      toggle('lights');add('B',0);down(53);cc(123,0);
      toggle('enabled');add('M',0);add('B',0);down(64);cc(64,127);up(64);cc(64,0);
      cc(67,127);tap(22);reset();
      return {inputs,views};
    });
    assert.deepEqual(errors,[]);
    const actions=inputs.join('\n')+'\n';
    const trace=execFileSync('out/trace',{input:actions,encoding:'utf8'}).trim().split('\n').filter(l=>l.startsWith('V '));
    assert.equal(trace.length,views.length);
    views.forEach((v,i)=>v.split(' ').forEach((value,j)=>assert.equal(trace[i].split(' ')[j],value,'UI mismatch at snapshot '+i+', field '+j)));
    fs.writeFileSync('out/feedback.txt',actions);
    console.log('Live mirror and optional strip match:',views.length,'Chromium snapshots × 88 keys, pedals, channel and velocity');
  } finally {await browser.close();}
})();
