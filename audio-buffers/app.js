const bench = {"groups": {"2-0": {"count": 4, "worst": 214, "misses": 0, "spikes": 0, "wet": 0, "dry_delay": 96, "wet_delay": 192, "releases": 24, "digest": "8cac9db0d1454d82c59c34a4a5064baba48607df91fcf820269602a8f2014fb5"}, "1-0": {"count": 4, "worst": 214, "misses": 0, "spikes": 0, "wet": 0, "dry_delay": 64, "wet_delay": 128, "releases": 24, "digest": "4f07cdf39cbef219ae7777919d1df240cdff439df6031fc56d2e5d0aebc9dd39"}, "3-0": {"count": 4, "worst": 214, "misses": 0, "spikes": 0, "wet": 0, "dry_delay": 128, "wet_delay": 256, "releases": 24, "digest": "36f7ac369e75a11b9de775dfa61d40d27a621f89697a968ddd445e0dfc232087"}, "2-1": {"count": 3, "worst": 867, "misses": 0, "spikes": 62, "wet": 0, "dry_delay": 96, "wet_delay": 192, "releases": 24, "digest": "8cac9db0d1454d82c59c34a4a5064baba48607df91fcf820269602a8f2014fb5"}, "1-1": {"count": 3, "worst": 860, "misses": 62, "spikes": 62, "wet": 1457, "dry_delay": 64, "wet_delay": 128, "releases": 24, "digest": "a629516a8540987a2d84a48ec0f84ebec71be61221d8ecaec3b93bf9fdf51fe5"}, "3-1": {"count": 3, "worst": 867, "misses": 0, "spikes": 62, "wet": 0, "dry_delay": 128, "wet_delay": 256, "releases": 24, "digest": "36f7ac369e75a11b9de775dfa61d40d27a621f89697a968ddd445e0dfc232087"}}, "score": [[600, 144, 62, 107], [740, 128, 62, 0], [1162, 144, 69, 85], [1272, 128, 69, 0], [1350, 144, 72, 93], [1490, 128, 72, 0], [1537, 144, 74, 113], [1737, 128, 74, 0], [1912, 144, 65, 84], [2072, 128, 65, 0], [2100, 144, 62, 100], [2100, 144, 69, 79], [2330, 128, 62, 0], [2330, 128, 69, 0], [2475, 144, 60, 94], [2655, 128, 60, 0], [2850, 144, 65, 105], [3030, 128, 65, 0], [3037, 144, 69, 95], [3225, 128, 69, 0], [3225, 144, 69, 90], [3390, 128, 69, 0], [3412, 144, 72, 106], [3577, 128, 72, 0], [3600, 144, 77, 105], [3600, 144, 65, 72], [3870, 128, 77, 0], [3870, 128, 65, 0], [3975, 144, 74, 94], [4170, 128, 74, 0], [4350, 144, 72, 92], [4480, 128, 72, 0], [4537, 144, 69, 98], [4677, 128, 69, 0], [4725, 144, 67, 103], [5025, 128, 67, 0], [5100, 144, 65, 78], [5260, 128, 65, 0], [5287, 144, 64, 80], [5432, 128, 64, 0], [5475, 144, 50, 82], [5475, 144, 62, 99], [5475, 144, 69, 70], [5475, 144, 77, 64], [5940, 128, 50, 0], [5940, 128, 62, 0], [5940, 128, 69, 0], [5940, 128, 77, 0]]};
'use strict';

const $ = id => document.getElementById(id);
const audioTracks = Array.from(document.querySelectorAll('button.track'));
const rate = 48000, frames = 240000, block = 32;
const seek = $('seek');
if (location.protocol === 'file:') document.querySelector('.brand').href = 'https://nevynit.github.io/miniMIDI-v2/';
const scope = document.querySelector('canvas');
const trackColors = [...document.querySelectorAll('.track')].map(e =>
  getComputedStyle(e).getPropertyValue('--tone').trim());
let engine, samples, lead, stress, observed;
let context, current, gain, tick, started, position = 0, selected = 2;

function draw() {
  if (!samples) return;
  const scale = window.devicePixelRatio || 1;
  const w = scope.width = Math.round(scope.clientWidth * scale);
  const height = scope.height = Math.round(scope.clientHeight * scale);
  const h = height / 4;
  const ctx = scope.getContext('2d');
  ctx.fillStyle = '#ffffff08';
  ctx.fillRect(0,(selected + 1) * h,w,h);
  for (let t = 0; t <= 20; t++) {
    ctx.fillStyle = t % 4 === 0 ? '#3d4c47' : '#1f302a';
    ctx.fillRect(Math.round(t * w / 20),0,1,height);
  }
  ctx.fillStyle = '#32403c';
  for (let t = 1; t <= 3; t++) {
    ctx.fillRect(0,h*t,w,1);
    ctx.fillRect(0,h*(t+.5),w,1);
  }
  const notes = new Map();
  ctx.fillStyle = trackColors[0];
  for (const [slot, status, key, velocity] of bench.score) {
    const x = w * slot / (frames / block);
    if (status === 144 && velocity) notes.set(key, x);
    else {
      const start = notes.get(key);
      ctx.fillRect(start, h * (.12 + (77-key) / 39), Math.max(2, x-start), .075*h);
      notes.delete(key);
    }
  }
  // Min/max buckets preserve narrow peaks. Every audio row shares one scale.
  for (let t = 0; t < 3; t++) {
    const y = h * (t + 1.5);
    ctx.fillStyle = trackColors[t+1];
    ctx.globalAlpha = t === selected ? 1 : .72;
    for (let x = 0; x < w; x++) {
      let lo = 0, hi = 0;
      const end = Math.floor((x+1)*frames/w);
      for (let i = Math.floor(x*frames/w); i < end; i++) {
        const sample = samples[4*i+t];
        lo = Math.min(lo,sample);
        hi = Math.max(hi,sample);
      }
      const factor = h / 25000;
      ctx.fillRect(x,y-hi*factor,1,Math.max(1,(hi-lo)*factor));
    }
  }
  ctx.globalAlpha = 1;
  if (observed.misses) {
    ctx.fillStyle = '#ff917a';
    for (let k = 60; k < frames / block; k += 120) {
      ctx.fillRect((k + 1 + lead) * block * w / frames, h+2, scale, h*.09);
    }
  }
}

function updatePosition(value) {
  position = Math.max(0,Math.min(frames,value));
  $('cursor').style.left = (position / frames * 100) + '%';
  seek.value = position;
  const time = (position/rate).toFixed(3);
  $('time').firstChild.nodeValue = time + ' ';
  const slot = Math.floor(Math.min(frames-1,position)/block);
  const number = n => String(n).padStart(4,'0');
  $('read').textContent = slot ? 'Read ' + number(slot-1) : 'Read —';
  $('wire').textContent = 'Wire ' + number(slot);
  $('write').textContent = slot && slot + lead < frames/block ? 'Write ' + number(slot+lead) : 'Write —';
  seek.setAttribute('aria-valuetext',time + ' seconds');
}

function controls(playing) {
  $('play').querySelector('span').textContent = playing ? 'Pause' : 'Play';
  $('play').querySelector('path').setAttribute('d',playing ? 'M4 3H8V17H4ZM12 3H16V17H12Z' : 'M4 2L18 10L4 18Z');
}

function pause() {
  if (!current) return;
  updatePosition(Math.round((context.currentTime - started)*rate));
  current.onended = null;
  // Fade monitor edits over 4 ms to keep a tap switch from sounding like
  // one of the deliberately missed blocks. WAV downloads use the raw samples.
  const now = context.currentTime;
  const level = gain.gain.value;
  gain.gain.cancelScheduledValues(now);
  gain.gain.setValueAtTime(level,now);
  gain.gain.linearRampToValueAtTime(0,now+.004);
  current.stop(now+.004);
  current = null;
  cancelAnimationFrame(tick);
  controls(false);
}

function play() {
  context ||= new AudioContext();
  context.resume().catch(() => { $('status').textContent = 'Enable browser audio and press Play'; });
  if (position === frames) updatePosition(0);
  const audio = context.createBuffer(1,frames,rate);
  const data = audio.getChannelData(0);
  for (let i = 0; i < frames; i++) data[i] = samples[4*i+selected] / 32768;
  current = context.createBufferSource();
  current.buffer = audio;
  gain = context.createGain();
  gain.gain.setValueAtTime(0,context.currentTime);
  gain.gain.linearRampToValueAtTime(1,context.currentTime+.004);
  current.connect(gain).connect(context.destination);
  current.onended = () => {
    current = null;
    cancelAnimationFrame(tick);
    controls(false);
    updatePosition(frames);
  };
  started = context.currentTime - position/rate;
  current.start(0,position/rate);
  controls(true);
  function frame() {
    updatePosition(Math.round((context.currentTime - started) * rate));
    tick = requestAnimationFrame(frame);
  }
  tick = requestAnimationFrame(frame);
}

function render() {
  if (!engine) return;
  const resume = Boolean(current);
  pause();
  lead = +document.querySelector('[name=lead]:checked').value;
  stress = +document.querySelector('[name=stress]:checked').value;
  observed = bench.groups[lead + '-' + stress];
  const ptr = engine._render(lead,stress);
  if (!ptr) throw Error('R02 render failed');
  samples = new Int16Array(engine.HEAP16.buffer,ptr,4*frames);
  const {count, misses, spikes, wet, dry_delay, wet_delay, worst, releases} = observed;
  const delay = n => +(n/48).toFixed(2) + ' <small>ms</small>';
  $('takes').textContent = count + ' takes · 5 s each';
  $('dry').innerHTML = delay(dry_delay);
  $('wet').innerHTML = delay(wet_delay);
  $('worst').innerHTML = worst + ' <small>µs</small>';
  $('misses').innerHTML = misses + ' <small>/ 7,500</small>';
  $('misses').classList.toggle('warning', !!misses);
  $('notes').innerHTML = releases + ' <small>/ 24</small>';
  $('status').classList.toggle('warning', !!misses);
  $('status').textContent = misses ? wet.toLocaleString('en-US') + ' echo samples differ' : '240,000 frames match';
  $('example').textContent = misses ? 'Hear +2 under load' : 'Hear +1 under load';
  $('explain').textContent = misses ?
    'The red marks show where B missed a send. Both receivers rejected the stale slot. Listen for short clicks in the synth and again in the echo.' :
    stress ? 'B took at least 860 µs on ' + spikes + ' jobs per take. With +' + lead + ', each still arrived in time. The echo stays exactly 12,000 samples behind the direct sound.' :
    'Each slot lasts 667 µs. A few longer jobs can leave gaps at +1. Try the same phrase under load, then switch to +2.';
  draw();
  updatePosition(position);
  if (resume) play();
}

function save() {
  const view = new DataView(new ArrayBuffer(44 + frames*2));
  function tag(offset,text) {
    for (let i = 0; i < text.length; i++) view.setUint8(offset+i,text.charCodeAt(i));
  }
  tag(0,'RIFF'); tag(8,'WAVEfmt '); tag(36,'data');
  for (const [off,v] of [[4,36+frames*2],[16,16],[24,rate],[28,rate*2],[40,frames*2]]) view.setUint32(off,v,true);
  for (const [off,v] of [[20,1],[22,1],[32,2],[34,16]]) view.setUint16(off,v,true);
  for (let i=0; i<frames; ++i) view.setInt16(44 + i*2,samples[4*i+selected],true);
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([view],{type:'audio/wav'}));
  link.download = 'Switchback-' + ['dry','bypass','echo'][selected] + '-plus' + lead + (stress ? '-load' : '') + '.wav';
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 5000);
}

$('play').onclick = () => current ? pause() : play();
$('reset').onclick = () => { pause(); updatePosition(0); };
$('save').onclick = save;
for (const el of document.querySelectorAll('input[type=radio]')) el.onchange = render;
for (const button of audioTracks) {
  button.onclick = () => {
    const resume = Boolean(current);
    pause();
    selected = +button.dataset.tap;
    for (const b of audioTracks) b.setAttribute('aria-pressed', b === button);
    draw();
    if (resume) play();
  };
}
$('example').onclick = () => {
  pause();
  updatePosition(0);
  document.querySelector('[name=lead][value="' + (observed.misses ? 2 : 1) + '"]').checked = true;
  document.querySelector('[name=stress][value="1"]').checked = true;
  audioTracks[2].click();
  render();
  play();
};
seek.oninput = () => {
  const target = +seek.value;
  const resume = Boolean(current);
  pause();
  updatePosition(target);
  if (resume) play();
};
new ResizeObserver(draw).observe(scope);
createR02().then(m => {
  engine = m;
  render();
  updatePosition(0);
  for (const id of ['play','example','save']) $(id).disabled = false;
}).catch(e => {
  $('status').textContent = 'Could not load the audio engine';
  console.error(e);
});
