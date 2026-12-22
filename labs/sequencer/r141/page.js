'use strict';
const byId = id => document.getElementById(id);
const tracks = [...document.querySelectorAll('.track')];
const names = tracks.map(row => row.querySelector('b').textContent);
const layers = [], sound = window.LabSound;
let wasm, tape, solo = -1, rolling = false, started, node, raf;

function turn(cmd, gain=10000, fault=0) {
  const values = wasm.UTF8ToString(wasm._runTurn(cmd,gain,fault)).split(',');
  const [boards,kept,error,ms,voices,peak,high] = [0,4,5,6,10,11,17].map(i=>Number(values[i]));
  return {boards,kept,error,ms,voices,peak,high,crc:values.at(-1),gain};
}
function pcm(dry) {
  const pos = wasm._samples(dry) >>> 1;
  return wasm.HEAP16.slice(pos, pos + 384000);
}
function phase() {
  return rolling ? (performance.now()-started)%4000/4000 : 0;
}
function drawHead() {
  const pos = phase();
  byId('head').style.left = pos*100+'%';
  byId('counter').textContent = `${1+Math.floor(pos*2)} · ${1+Math.floor(pos*8)%4}`;
  if (rolling) raf = requestAnimationFrame(drawHead);
}
function cut() {
  if (node) {
    node.stop();
    node.disconnect();
    node = null;
  }
}
function monitor() {
  if (!rolling || !sound.listening) return cut();
  const ctx = sound.context();
  const input = solo<0 ? tape : layers[solo].dry;
  const buffer = ctx.createBuffer(2, 192000, 48000);
  for (let c=0;c<2;c++) {
    const channel = buffer.getChannelData(c);
    for(let i=0;i<channel.length;i++) channel[i] = input[2*i+c]/32768;
  }
  // Audition edits in place. A short monitor crossfade never reaches the tape.
  const next = ctx.createBufferSource(), gain = ctx.createGain();
  next.buffer = buffer;
  next.loop = true;
  next.connect(gain).connect(sound.output);
  const now = ctx.currentTime;
  const offset = node ? (now-node.origin)%4 : phase()*4;
  next.origin = now-offset;
  next.volume = gain.gain;
  if (node) {
    node.volume.cancelScheduledValues(now);
    node.volume.setValueAtTime(node.volume.value,now);
    node.volume.linearRampToValueAtTime(0,now+.012);
    node.stop(now+.012);
    next.volume.setValueAtTime(0,now);
    next.volume.linearRampToValueAtTime(1,now+.012);
  }
  next.start(now,offset);
  node = next;
}
function transport(on) {
  rolling = on;
  if (on) started = performance.now();
  else wasm._stopReel();
  cancelAnimationFrame(raf);
  drawHead();
  byId('machine').classList.toggle('rolling',on);
  byId('play').disabled = on;
  byId('play').textContent = on ? 'Playing' : '▶ Play';
  byId('stop').disabled = !on;
  monitor();
}
function waveform(canvas, dry, color) {
  const g = canvas.getContext('2d');
  g.clearRect(0,0,1200,150);
  if (!dry) return;
  g.fillStyle = color;
  for(let bin=0;bin<400;bin++) {
    let peak = 0;
    for(let i=bin*960;i<(bin+1)*960;i++) peak=Math.max(peak,Math.abs(dry[i]));
    const h = Math.min(74,peak/120);
    g.fillRect(bin*3,75-h,2,h*2);
  }
}
function show(message, warn=false) {
  byId('status').textContent = message;
  byId('status').classList.toggle('warn', warn);
  const n = layers.length;
  byId('undo').disabled = n<2;
  for (const id of ['feedback','stall']) byId(id).disabled = n===3;
  tracks.forEach((row,i)=>{
    const l=layers[i], button=row.querySelector('button');
    row.querySelector('small').textContent = l ? `Tape ${l.board} · ${l.voices} freed` : i===1?'Chords':'Melody';
    button.disabled = i>n || (i===0 && n===1);
    button.classList.toggle('next',i===n);
    button.textContent = l ? (solo===i?'Full mix':'Solo') : '+ Add '+names[i];
    if (l) button.setAttribute('aria-pressed',String(i===solo));
    else button.removeAttribute('aria-pressed');
    button.setAttribute('aria-label',l && i!==solo ? 'Solo '+names[i] : button.textContent);
    waveform(row.querySelector('canvas'),l?.dry,row.style.getPropertyValue('--ink'));
  });
  monitor();
}
function edit(cmd) {
  const gain = cmd>0 && layers.length ? +byId('feedback').value : 10000;
  const fault = cmd>0 && layers.length ? +byId('stall').value : 0;
  const r = turn(cmd,gain,fault);
  solo = -1;
  if (cmd>0) byId('stall').value = '0';
  if (r.error) {
    const recovered = turn(0);
    if (recovered.error || recovered.crc!==layers.at(-1).crc) throw Error('Replay failed');
    tape = pcm(0);
    byId('report').textContent = `Stopped at ${r.ms} ms. Write queue ${r.high}/16 pages. Restored ${recovered.crc}.`;
    show(`Queue full at ${r.ms} ms. Kept the previous tape. ` +
         (r.boards===1 ? 'Try two boards.' : 'Try the overdub again.'), true);
    return;
  }
  if (cmd>0) layers.push({...r,dry:pcm(1),board:r.boards===2 && r.kept===2?'C':'B'});
  else layers.pop();
  tape = pcm(0);
  const last = layers.at(-1);
  byId('report').textContent = `${r.kept} of 3 layers · Peak ${r.peak}/32767 · 0 clips · Write queue ${last.high}/16 · CRC ${r.crc}. All 192,000 stereo frames match after unloading the score and voices.`;
  show(cmd<0 ? `Undone. Back to ${names.slice(0,r.kept).join(' + ')}.` :
       r.kept===1 ? 'The rhythm section is on tape. Press Play, then add Felt.' :
       `${names[r.kept-1]} on tape. ${r.voices} voices free. Previous mix at ${gain/100}%.`);
}
function reset() {
  transport(false);
  layers.length = 0;
  wasm._resetReel(+byId('boards').value===2);
  edit(1);
}
createReel().then(m=>{
  wasm=m;
  reset();
  byId('play').onclick=()=>transport(true);
  byId('stop').onclick=()=>transport(false);
  byId('undo').onclick=()=>edit(-1);
  byId('boards').onchange=reset;
  tracks.forEach((row,i)=>{
    row.querySelector('button').onclick=()=>{
      if (i===layers.length) return edit(1);
      solo = solo===i ? -1 : i;
      show(solo<0 ? 'Full mix from tape.' : `Solo · ${names[i]}. Choose Full mix to hear the tape.`);
    };
  });
  sound.onMonitor(monitor);
  window.addEventListener('pagehide',()=>transport(false));
  byId('loading').hidden=true;
  byId('ready').hidden=false;
}).catch(err=>{
  byId('loading').textContent='The tape could not be prepared. Reload to try again.';
  console.error(err);
});
