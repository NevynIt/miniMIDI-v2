'use strict';
const $ = id => document.getElementById(id);
const use = (id, value) => { $(id).textContent = value; };
const all = selector => [...document.querySelectorAll(selector)];
const clamp = (x, lo, hi) => Math.min(hi, Math.max(x, lo));
const signed = n => (n > 0 ? '+' : '') + n;
const dB = linear => linear ? (20*Math.log10(linear)).toFixed(1) : '−∞';
const hz = x => x ? x.toFixed(1)+' Hz' : '—';
const shots = {
  attack: [18944,1024,0,1,0,1,0,19296],
  echo: [31168,2048,1,0,0,1,0,31392],
  tie: [102912,2048,1,1,0,1,0,103200],
  chord: [174976,4096,2,0,0,4,0,175736],
  burst: [174976,4096,3,0,0,3,1,175940],
  silence: [0,512,2,1,0,4,0,256],
};
const links = [
  ['B direct','C bypass','The same signal reaches C’s bypass 96 frames after B. Both traces use A’s clock.'],
  ['C bypass','C echo','The echo adds one repeat after 12,000 frames. C’s bypass is time-aligned.'],
  ['C bypass','A mix R','The right channel combines echo, Colour, Pan and drive. Lower the drive to check clipping.'],
  ['C echo','A mix R','The input already includes the echo. Compare it with the driven right channel.']
];
const tags = ['','A score','B synth','C return','A controls','C repeat'];
const colours = ['','#2e829a','#007968','#a95d26','#7952ac','#66798c'];
const notes = ['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
const packet = 'WASM_BASE64';
const report = /*TIMES*/;
let api, scene = 'chord', mode = 'both', data, hot = -1, anchor;
const state = {first:0, n:4096, link:2, lane:0, port:0, gain:4, flood:0, frame:0};
const dimensions = ['first','n','link','lane','port','gain','flood','frame'];
const hzRate = 48000, duration = 240000;
const tints = {dry:'#62dace',wet:'#ffb26a',control:'#c2a1ff',alert:'#ff816c'};

function makeRow(body, values) {
  const row = body.insertRow();
  for (const value of values) {
    const cell = row.insertCell();
    if (value instanceof Node) cell.append(value);
    else cell.textContent = value;
  }
  return row;
}
function timing() {
  const table = $('times').tBodies[0];
  for (const r of report) {
    const pair = key => r.off[key]+' → '+r.on[key];
    makeRow(table,[r.runtime==='wasm'?'Node WASM':'Native C++', r.flood?'CC burst':'Chord',
      signed(r.paired_us)+' µs',pair('p99'),pair('worst'),pair('misses')]);
  }
  const analysis=report.map(r=>r.final_with_analysis);
  const missed=analysis.reduce((sum,r)=>sum+r.misses,0);
  const medians=analysis.map(r=>r.p50/1000);
  use('analysisCost','Including level analysis and both 8,192-point spectra in the final job missed '+
    missed+' of '+48*analysis.length+' deadlines. Median times ranged from '+
    Math.min(...medians).toFixed(2)+' to '+Math.max(...medians).toFixed(2)+' ms.');
  use('memory', 'Full capture reserves '+api.retained().toLocaleString('en-US')+
    ' bytes for 8,192 frames and 64 events. The 2,048-frame variant uses 25,628 bytes. Both fit internal memory in isolation. No PSRAM is required.');
}
function label(e) {
  if (e.status===176) return 'CC'+e.key+' · '+e.value;
  const note=notes[e.key%12]+(Math.floor(e.key/12)-1);
  return note+(e.status===144?' on · '+e.value:' off');
}
const hexBytes = e => [e.status,e.key,e.value].map(n=>n.toString(16).padStart(2,'0').toUpperCase()).join(' ');
const matches = (e, source) => source && e.origin===source.origin && e.order===source.order &&
  e.status===source.status && e.key===source.key;

function follow(e) {
  anchor=e;
  $('follow').hidden=!e;
  if (!e) return;
  use('name',label(e));
  use('bytes',hexBytes(e));
  const paths=$('paths');
  paths.replaceChildren();
  $('write').hidden=e.port!==4;
  paths.hidden=e.port===4;
  if(e.port===4) {
    use('write',(e.key===1?'Colour and Pan':'Colour')+' · 240-frame glide from '+e.frame);
    return;
  }
  // The R02 fixture uses lead +2 on each hop. A timestamp is a navigation
  // target, not a second store of audio. Fetch a new window for distant tags.
  for (const [port,delay] of [[1,0],[2,96],[3,192],[5,12192]]) {
    const b=document.createElement('button');
    const dest=e.origin+delay;
    b.textContent=tags[port]+' · '+dest;
    b.dataset.frame=dest;
    b.title='Go to frame '+dest+' (+'+delay+'). Keep the current event filter.';
    b.onclick=()=>{
      if(dest<state.first || dest>=state.first+state.n) {
        state.frame=dest;
        state.first=dest-state.n/4;
        render(e);
      }
      cursor(dest,true);
    };
    paths.append(b);
  }
}
function listEvents() {
  const body = $('events').tBodies[0];
  body.replaceChildren();
  $('list').scrollTop=0;
  use('count',data.events.length);
  $('empty').hidden=!!data.events.length;
  $('list').hidden=!data.events.length;
  $('lost').hidden=!data.lost;
  use('lost',data.lost+' matching rows dropped after the 64th. All control writes still reached the mix.');
  for (const e of data.events) {
    const bytes = hexBytes(e);
    const button=document.createElement('button');
    button.textContent=e.frame;
    button.setAttribute('aria-label','Go to frame '+e.frame+', '+tags[e.port]+', '+label(e));
    const r=makeRow(body,[button,tags[e.port],label(e),bytes,e.origin,'+'+(e.frame-e.origin)+' f']);
    r.style.setProperty('--tag',colours[e.port]);
    r.title='Source frame '+e.origin+' · '+bytes+' · Order '+e.order;
    r.addEventListener('click',()=>{follow(e);cursor(e.frame,true);});
  }
}
function cursor(frame,focus=false) {
  const s=state;
  s.frame=clamp(frame,s.first,s.first+s.n-1);
  const el=$('screen'), pos=s.frame-s.first;
  const x=data.p[pos];
  use('pos',s.frame);
  use('dryValue','Dry '+x.dry);
  use('wetValue','Wet '+x.wet);
  use('deltaValue','Δ '+signed(x.wet-x.dry));
  const lane=s.lane?'Pan':'Colour';
  use('controlValue',lane+' '+(x.value/100).toFixed(2)+'%');
  el.setAttribute('aria-valuenow',s.frame);
  el.setAttribute('aria-valuetext','Frame '+s.frame+', dry '+x.dry+', wet '+x.wet+', target '+
    x.goal/100+' percent, '+lane+' '+x.value/100+' percent');
  const rows=$('events').tBodies[0].rows;
  data.events.forEach((e,i)=>{
    rows[i].classList.toggle('match',s.frame===e.frame);
    rows[i].classList.toggle('related',!!matches(e,anchor));
  });
  for(const b of $('paths').children) b.setAttribute('aria-pressed',+b.dataset.frame===frame);
  if(focus) {
    listenAtCursor();
    el.focus({preventScroll:true});
    if(el.getBoundingClientRect().top<0) el.scrollIntoView({block:'center'});
  }
  drawWave();
}
function render(keep) {
  const s=state;
  s.first=clamp(Math.round(s.first),0,duration-s.n);
  if (!api.capture(s.first,s.n,s.link,s.lane,s.port,s.gain,s.flood)) {
    throw Error('Capture rejected or incomplete. Reset the preset to try again.');
  }
  const memory=api.memory.buffer;
  const view=new DataView(memory);
  const addr=api.points();
  const p=Array.from({length:s.n},(_,i)=>{
    const a=addr+i*12;
    return {dry:view.getInt16(a,true),wet:view.getInt16(a+2,true),
      goal:view.getInt16(a+4,true),value:view.getInt16(a+6,true),raw:view.getInt32(a+8,true)};
  });
  const events=Array.from({length:api.rows()},(_,i)=>{
    const a=api.events()+16*i;
    return {frame:view.getUint32(a,true),origin:view.getUint32(a+4,true),port:view.getUint8(a+8),
      order:view.getUint8(a+9),status:view.getUint8(a+10),key:view.getUint8(a+11),value:view.getUint8(a+12)};
  });
  data={p,events,lost:api.drops(),stats:new Float64Array(memory,api.levels(),12),
    bins:[0,1].map(c=>new Float32Array(memory,api.bins(c),s.n/2+1))};
  const m=data.stats;
  $('error').hidden=true;
  $('screen').setAttribute('aria-valuemin',s.first);
  $('screen').setAttribute('aria-valuemax',s.first+s.n-1);
  for (const id of ['start','position']) {
    $(id).max=duration-s.n;
    $(id).value=s.first;
  }
  for(const id of ['link','lane','port','gain']) $(id).value=s[id];
  $('flood').checked=!!s.flood;
  $('size').value=s.n;
  $('gain').disabled=s.link<2;
  use('gainText',s.link<2?'Off':s.gain+'×');
  $('prev').disabled=s.first===0;
  $('next').disabled=s.first===duration-s.n;
  use('before',links[s.link][0]);
  use('after',links[s.link][1]);
  use('description',links[s.link][2]+(s.flood?' Burst starts at frame 175917.':''));
  use('span',(s.n/48).toFixed(2)+' ms');
  for(const [suffix,base] of [['D',0],['W',4]]) {
    use('rms'+suffix,dB(m[base]/32768));
    use('peak'+suffix,dB(m[base+1]/32768));
    use('rail'+suffix,m[base+2]);
    $('rail'+suffix).classList.toggle('warn',m[base+2]>0);
  }
  $('clip').disabled=!m[8];
  use('clip',m[8] ? m[8]+' clipped ↗':'No clipping');
  use('difference','Δ RMS '+dB(m[11]/32768)+' dBFS');
  use('resolution','Hann · '+(hzRate/s.n).toFixed(2)+' Hz/bin');
  use('engine','WASM · '+s.n.toLocaleString('en-US')+' frames · Memory only');
  listEvents();
  follow(keep || events.find(e=>e.frame===s.frame) || events[0]);
  hot=-1;
  cursor(s.frame);
  spectrum();
}
function load(name,listen=true) {
  scene=name;
  shots[name].forEach((value,i)=>state[dimensions[i]]=value);
  all('[data-scene]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.scene===scene));
  setMode('both');
  render();
  if(listen) preview.play();
}
function setMode(m) {
  mode=m;
  all('[data-view]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.view===mode));
}
function move(first) {
  const offset=state.frame-state.first;
  state.first=clamp(first,0,duration-state.n);
  state.frame=state.first+offset;
  render();
}
function failure(e) {
  $('error').hidden=false;
  use('error',e.message||'Unable to start the local viewer.');
}
