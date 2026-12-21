'use strict';
const $ = id => document.getElementById(id);
const files = /*FIXTURES*/{};
const rate = 48000, stop = 768000, panic = 672096;
const pitches = [62, 65, 69, 72], names = ['D4','F4','A4','C5'];
const colors = ['#ffda8f','#83baff','#bfadff','#83efc9','#ff987d'];
const title = ['flash','rhythm','reed','break_tail','return_tail','panic','synth','bank'];
const cues = [...document.querySelectorAll('.cues button')];
const sound = window.LabSound;
let player, pass = 0, pcm, events, bandStates, states, notes, buffer, source;
let base = 0, started = 0, running = false, animation;
const round = n => n.toLocaleString('en-US');

function makeKeys() {
  const naturals = [60,62,64,65,67,69,71,72,74,76];
  let board = '<rect width="304" height="96" rx="8" fill="#060809"/>';
  naturals.forEach((n,i) => {
    const k = pitches.indexOf(n), x = 5+i*29.5;
    board += `<rect id="key${n}" x="${x}" y="5" width="27.5" height="85" rx="3"
       fill="${k<0?'#69717b':'#eae6d9'}"/>`;
    if (k>=0) board += `<text x="${x+14}" y="80" fill="#142329" font-family="Plex" font-size="12" text-anchor="middle">${names[k]}</text>`;
  });
  for (const i of [1,2,4,5,6,8,9]) {
    const x = 29.5*i-4;
    board += `<rect x="${x}" width="16" height="53" rx="3" fill="#090b0e"/><rect x="${x+2}" y="2" width="12" height="46" rx="2" fill="#22282f"/>`;
  }
  $('keys').innerHTML = board;
}

function read(report, tag) {
  return report.split('\n').filter(line => line.startsWith(tag+','))
    .map(line => line.split(',').slice(1).map(Number));
}
function bars(records) {
  const open = new Map(), result = [];
  for (const [at,track,origin,status,pitch,value] of records) {
    const id = origin*128+pitch;
    if ((status & 240) === 128) {
      const current = open.get(id);
      if (current) current.until = origin===14 && at===684048 ? 756000 : at;
      open.delete(id);
    }
    if ((status & 240) !== 144 || !value) continue;
    const lane = origin===14 ? 4 : [0,1,3,2][track];
    const hit = {at,lane,pitch,value,until:track===0 ? at+3300 : stop};
    if (track) open.set(id,hit);
    result.push(hit);
  }
  const cutoff = [stop,stop,stop,384000,576000,panic,stop,stop][pass];
  return result.filter(hit => hit.at<cutoff)
    .map(hit => ({...hit,until:Math.min(hit.until,cutoff)}));
}

function plot() {
  const x = f => 1024*f/stop;
  let svg = '<rect x="512" width="256" height="260" fill="#83efc9" opacity=".045"/>';
  for (let i=1;i<32;++i) {
    const alpha = i%8===0 ? .23 : i%4===0 ? .15 : .052;
    svg += `<path d="M${32*i} 0v260" stroke="#d4e5e9" opacity="${alpha}"/>`;
  }
  for (let row=1;row<=5;++row)
    svg += `<path d="M0 ${40*row}h1024" stroke="#292f36"/>`;
  for (const {at,until,lane,pitch,value} of notes) {
    const muted = pass===1 && lane>1 || pass===2 && lane<3;
    const offset = [(pitch-60)*7,(pitch-38)*1.8,(pitch-50)*1.8,(pitch-62)*2.25,(pitch-62)*2.25][lane];
    const width = Math.max(3,x(until-at)-.8);
    const alpha = muted ? .11 : .48+.52*value/127;
    svg += `<rect x="${x(at)}" y="${40*lane+28-offset}" width="${width}" height="6" rx="2"
       fill="${colors[lane]}" opacity="${alpha}"/>`;
  }
  // Each pair of vertical peaks represents 1,500 frames of rendered stereo.
  let wave = '';
  for (let i=0;i<512;++i) {
    let l=0,r=0;
    for (let j=i*3000;j<(i+1)*3000;j+=2) {
      l=Math.max(l,Math.abs(pcm[j]));
      r=Math.max(r,Math.abs(pcm[j+1]));
    }
    if (l+r) wave += `M${2*i+1} ${230-26*Math.sqrt(l/16000)}V${230+26*Math.sqrt(r/16000)}`;
  }
  svg += `<path d="M0 230H1024" stroke="#343b44"/><path d="${wave}" stroke="#cdd4db" stroke-width="1.5"/>`;
  if (pass===5) svg += `<path d="M${x(panic)} 0V260" stroke="#ff987d" stroke-width="2" stroke-dasharray="4 3"/>`;
  $('score').innerHTML = svg;
}

function message(f) {
  if (f===stop) return pass===5 ? 'Panic stayed latched through the end.' : 'Stop · All voices and echoes clear.';
  if (pass===5 && f>=panic) return 'Shift + Stop · Panic silences the held chord.';
  if (pass===3 && f>=384000 || pass===4 && f>=576000) {
    const last = pass===3 ? 433705 : 625705;
    return f>last ? 'The last echo has faded.' : 'Inputs muted · Only the earlier echoes remain.';
  }
  if (f===0 && !running) return 'Press Play or cue any two bars.';
  if (f<168000) return 'Record · Catch D4, F4, A4 and C5 on Reed.';
  if (f<192000) return 'Record off · Hands away.';
  if (f<336000) return 'Loop · The four notes return as Tone opens.';
  if (f<384000) return 'Clip Stop · The break is queued for bar 5.';
  if (f<528000) return pass===1 ? 'Four seconds of digital silence.' : 'Break · Reed and Pad carry the tune.';
  if (f<576000) return 'Return queued · Kit and Bass come back together.';
  if (f<666000) return 'Bar 7 · The rhythm section is back.';
  if (f<684048) return 'Live Dm7 · Four held keys over the loop.';
  if (f<756000) return 'Pedal down · The clip releases C5 independently.';
  return 'Pedal up · Wait for Stop.';
}

function paint(f) {
  const idle = f===0 && !running;
  const state = states.findLast(s => s[0]<=f);
  for (let i=0;i<cues.length;i++)
    cues[i].setAttribute('aria-current',String(i===Math.min(3,Math.floor(f/192000))));
  $('position').value = f;
  $('position').setAttribute('aria-valuetext', round(f)+' frames, '+(f/rate).toFixed(3)+' seconds');
  $('head').style.left = (f/stop*100)+'%';
  $('time').textContent = (f/rate).toFixed(2);
  $('frame').textContent = round(f)+' fr';
  $('action').textContent = message(f);
  $('kit').dataset.state = idle ? 0 : state[13];
  $('bass').dataset.state = idle ? 0 : state[14];
  for (const [i,n] of pitches.entries()) {
    const active = notes.find(hit => hit.lane>=3 && n===hit.pitch && f>=hit.at && f<hit.until);
    $('key'+n).setAttribute('fill',active ? colors[active.lane] : '#eae6d9');
    $('cells').children[i].classList.toggle('active',!!active);
  }
}
function now() {
  if (!running) return base;
  const elapsed = source ? sound.context().currentTime-started : (performance.now()-started)/1000;
  return Math.min(stop, base + Math.max(0, Math.floor(elapsed*rate)));
}
function halt() {
  cancelAnimationFrame(animation);
  if (source) {
    source.stop();
    source.disconnect();
    source = null;
  }
}
function tick() {
  const f = now();
  if (f===stop) return cue(stop,false);
  paint(f);
  animation = requestAnimationFrame(tick);
}
function cue(f, go=running) {
  halt();
  running = go && f<stop;
  base=f;
  $('play').querySelector('span').textContent = running ? 'Pause' : f===stop ? 'Replay' : 'Play';
  $('play').querySelector('path').setAttribute('d',running ? 'M4 3h4v14H4zM12 3h4v14h-4z' : 'M4 2L18 10L4 18Z');
  paint(f);
  if (!running) return;
  if (sound.listening) {
    const ctx=sound.context();
    if (!buffer) {
      buffer = ctx.createBuffer(2,stop,rate);
      const l=buffer.getChannelData(0), r=buffer.getChannelData(1);
      for (let i=0;i<stop;i++) {
        l[i] = pcm[i*2]/32768;
        r[i] = pcm[i*2+1]/32768;
      }
    }
    source=ctx.createBufferSource();
    source.buffer=buffer;
    source.connect(sound.output);
    started=ctx.currentTime;
    source.start(started,f/rate);
  } else started=performance.now();
  animation=requestAnimationFrame(tick);
}

function render() {
  const f=now();
  halt();
  pass=Number($('pass').value);
  const report=player.UTF8ToString(player._rehearse(pass,48));
  buffer=null;
  pcm=new Int16Array(player.HEAP16.buffer, player._samples(), stop*2);
  if (pass===0) {
    events=read(report,'N');
    bandStates=read(report,'S');
    $('cells').innerHTML=read(report,'C').map(([k,n,v],i)=>
      `<div class="cell"><small>Step ${k+1}</small><strong>${names[i]}</strong><small>Vel ${v}</small><i style="--v:${100*v/127}%"></i></div>`
    ).join('');
  }
  states=pass===5 ? read(report,'S') : bandStates;
  notes=bars(events);
  plot();
  const [, , flash,bank,steals]=read(report,'T')[0];
  const info=files['bars.csv'].split('\n').find(line=>line.startsWith(title[pass]+',all,')).split(',');
  $('result').textContent = `${$('pass').selectedOptions[0].text} · Stereo CRC32 ${info[7]} · peak ${info[6]} · ${flash+bank} sample starts · ${steals} stolen attacks. The full bank uses public sample data in memory.`;
  if (steals) $('result').textContent += ' At frame 672,000 all four attack slots fill. The held synth notes continue.';
  cue(({3:360000,4:552000,5:624000})[pass] ?? (f===stop ? 0 : f));
}
function exportWav() {
  const blob = new ArrayBuffer(44+pcm.byteLength);
  const view=new DataView(blob);
  function put(offset,s) { for(let i=0;i<s.length;++i) view.setUint8(offset+i,s.charCodeAt(i)); }
  put(0,'RIFF'); put(8,'WAVEfmt '); put(36,'data');
  for(const [i,n] of [[4,blob.byteLength-8],[16,16],[24,rate],[28,4*rate],[40,pcm.byteLength]])
    view.setUint32(i,n,true);
  for(const [i,n] of [[20,1],[22,2],[32,4],[34,16]]) view.setUint16(i,n,true);
  new Int16Array(blob,44).set(pcm);
  const a=document.createElement('a');
  a.download='Two-bars-clear-'+title[pass]+'.wav';
  a.href=URL.createObjectURL(new Blob([blob],{type:'audio/wav'}));
  a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),1000);
}
async function boot() {
  makeKeys();
  player=await createLive();
  render();
  $('grid').ontoggle=()=>{
    if (!$('grid').open || $('grid-results').children.length) return;
    // The diagnostic uses a fresh panel and separate scratch audio. Opening
    // this table never changes the rendered mix or starts playback.
    const rows=player.UTF8ToString(player._gridProbe()).trim().split('\n')
      .map(row=>row.split(',').map(Number));
    for (const [pressed,,source] of rows) {
      if (source!==14) continue;
      const clips=rows.filter(([f,,s])=>f===pressed && s===6).map(row=>row[1]/48);
      const tr=$('grid-results').insertRow();
      for (const v of [pressed/48,clips.length===2 ? clips[0] : null,clips.at(-1)])
        tr.insertCell().textContent=v===null ? 'None' : v+' ms';
    }
  };
  $('play').onclick=()=>cue(!running && base===stop ? 0 : now(),!running);
  $('reset').onclick=()=>cue(0,false);
  $('position').oninput=e=>cue(Number(e.target.value));
  $('pass').onchange=render;
  $('wav').onclick=exportWav;
  for (const el of cues) el.onclick=()=>cue(Number(el.dataset.f));
  for (const id of ['play','reset','position','pass','wav']) $(id).disabled=false;
  for (const [name,text] of Object.entries(files)) {
    const link=document.createElement('a');
    link.download=name;
    link.href=URL.createObjectURL(new Blob([text],{type:'text/csv'}));
    link.textContent=name;
    $('downloads').append(link);
  }
  sound.onMonitor(()=>{ if (running) cue(now()); });
  window.addEventListener('pagehide',()=>cue(now(),false));
}
boot().catch(err=>{
  $('action').textContent='The local player could not load. Reload to try again.';
  console.error(err);
});
