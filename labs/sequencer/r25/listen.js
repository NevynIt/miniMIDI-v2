// The page is self-contained. No audio context exists until the player presses Play.
const $ = s => document.querySelector(s);
const layers = [$('#glass'),$('#felt')], parts = [...document.querySelectorAll('.group button')];
const {hz, frames, stride} = Print;
const bars = /*BAR_FRAMES*/[];
const from = bars[2], until = bars[4];
const focus = [[0],[1,2],[3,4],[5],[6]];
const position = $('#position'), signal = $('#signal');
let takes, version = 0, part = 0, offset = 0, looping = false;
let context, active, animation, scrubbing = false;

for (let i=0; i<36; i++) {
  const shape = document.createElementNS('http://www.w3.org/2000/svg','ellipse');
  const angle = -13 + i * 2.8;
  shape.setAttribute('transform', 'translate('+(52+i*3)+' '+(94-24*Math.sin(i/15))+') rotate('+angle+')');
  shape.setAttribute('rx', 25 + i/6);
  shape.setAttribute('ry', 66 - i/3);
  shape.setAttribute('stroke','#7e2a1c');
  shape.setAttribute('stroke-width','1.1');
  shape.setAttribute('fill', i%4===0 ? '#ffd2a2':'#cf5230');
  shape.setAttribute('fill-opacity', '.38');
  $('#threads').appendChild(shape);
}
bars.slice(0,-1).forEach((frame,i) => {
  const mark = document.createElement('span');
  mark.style.left = frame * 100 / frames + '%';
  if (i===2) mark.className = 'change';
  mark.textContent = i + 1;
  $('#bars').appendChild(mark);
});
position.max = frames - 1;
function sample(pcm,i) {
  return pcm[i+focus[part][0]*2] + (focus[part].length===2 ? pcm[i+focus[part][1]*2] : 0);
}
function wave() {
  if (!takes) return;
  const pcm = takes[version].pcm;
  const w = signal.clientWidth, h = signal.clientHeight;
  const ratio = window.devicePixelRatio || 1;
  signal.width = w * ratio;
  signal.height = h * ratio;
  const ctx = signal.getContext('2d');
  ctx.scale(ratio,ratio);
  ctx.fillStyle = '#ffffff40';
  ctx.fillRect(0,h/2,w,1);
  ctx.fillStyle = getComputedStyle(document.body).getPropertyValue('--accent');
  const step = w > 650 ? 3 : 2;
  for(let x=0;x<w;x+=step) {
    let l=0,r=0;
    const end = Math.min(frames,Math.floor((x+step)*frames/w))*stride;
    for(let i=Math.floor(x*frames/w)*stride;i<end;i+=stride) {
      l = Math.max(l, Math.abs(sample(pcm,i)));
      r = Math.max(r, Math.abs(sample(pcm,i+1)));
    }
    const a = (h/2-20) * Math.sqrt(l/26000), b = (h/2-20) * Math.sqrt(r/26000);
    if (a+b>0) ctx.fillRect(x,h/2-a,step-1,a+b);
  }
}
function at() {
  if (!active) return offset;
  const here = offset + Math.max(0, Math.floor((context.currentTime-active.when)*hz));
  if (looping && here >= until) return from + (here-from) % (until-from);
  return Math.min(frames,here);
}
function show() {
  if (scrubbing) return;
  const frame = at();
  position.value = frame;
  $('#needle').style.left = 'min(calc(100% - 2px), '+(frame*100/frames)+'%)';
  $('#now').value = '00:'+(frame/hz).toFixed(2).padStart(5,'0');
  position.setAttribute('aria-valuetext',(frame/hz).toFixed(2)+' seconds');
  if (active && frame===frames) pause();
  if (active) animation = requestAnimationFrame(show);
}
function controls() {
  $('#loop').setAttribute('aria-pressed',looping);
  $('#repeat').hidden = !looping;
  $('#play span').textContent = active ? 'Pause' : 'Play';
  $('#icon').setAttribute('d',active ? 'M4 3h4v14H4zm8 0h4v14h-4z':'M4 2L18 10 4 18Z');
  $('#current').textContent = (version ? 'B · Felt':'A · Glass') + '  /  ' + parts[part].textContent;
  $('#save span').textContent = version ? 'Save B WAV':'Save A WAV';
  parts.forEach((b,i)=>b.setAttribute('aria-pressed',part===i));
  layers.forEach((b,i)=>b.setAttribute('aria-pressed',version===i));
  document.body.dataset.layer = version;
}
function fade(gain, target, time) {
  gain.cancelScheduledValues(time);
  gain.setTargetAtTime(target,time,.003);
}
function pause() {
  if (!active) return;
  offset = at();
  const t = context.currentTime;
  active.sources.forEach(({node,level})=>{
    fade(level.gain,0,t);
    node.stop(t+.025);
  });
  active = null;
  cancelAnimationFrame(animation);
  controls();
  show();
}
function play() {
  if (!context) context = new AudioContext({sampleRate:hz});
  if (context.state === 'suspended') context.resume();
  if (offset >= frames) offset = 0;
  if (looping && (offset < from || offset >= until)) offset = from;
  // Both sources share one start time. A/B only changes monitor gains.
  const sources = takes.map(({pcm}) => {
    const node = context.createBufferSource(), level = context.createGain();
    const buffer = context.createBuffer(2,frames,hz);
    for(let ch=0;ch<2;ch++) {
      const data = buffer.getChannelData(ch);
      for(let f=0, i=ch;f<frames;f++,i+=stride) data[f] = sample(pcm,i)/32768;
      if (looping) {
        for(let i=0;i<144;i++) {
          data[from+i] *= i/144;
          data[until-i-1] *= i/144;
        }
      }
    }
    node.buffer = buffer;
    node.loop = looping;
    node.loopStart = from / hz;
    node.loopEnd = until / hz;
    level.gain.value = 0;
    node.connect(level).connect(context.destination);
    return {node,level};
  });
  const when = context.currentTime + .008;
  active = {when,sources};
  sources.forEach(({node,level},i)=>{
    fade(level.gain,Number(i===version),when);
    node.start(when,offset/hz);
  });
  controls();
  show();
}
function toggle() {
  if (!takes) return;
  try { if (active) pause(); else play(); }
  catch { $('#info').textContent = 'Preview unavailable here. Save a WAV to listen.'; }
}
function choose(v) {
  version = v;
  if (active) {
    const t = Math.max(context.currentTime,active.when);
    active.sources.forEach(({level},i)=>fade(level.gain,Number(i===v),t));
  }
  controls();
  wave();
}
function seek(frame,repeat = looping) {
  const resume = !!active;
  pause();
  offset = frame;
  looping = repeat && frame >= from && frame < until;
  controls();
  if (resume) play(); else show();
}
layers.forEach((button,i)=>button.onclick=()=>choose(i));
parts.forEach((button,i)=>button.onclick=()=>{
  part = i;
  const frame = at();
  if (i===3 && (frame<168000 || frame>249600)) seek(168000,false);
  else if (i===4 && frame>24000) seek(0,false);
  else seek(frame);
  wave();
});
$('#play').onclick = toggle;
$('#reset').onclick = ()=>seek(0);
$('#jump').onclick = ()=>seek(from);
$('#loop').onclick = ()=>seek(looping ? at() : from,!looping);
position.oninput = () => {
  scrubbing = true;
  const pos = Number(position.value);
  $('#needle').style.left = pos*100/frames + '%';
  $('#now').value = '00:'+(pos/hz).toFixed(2).padStart(5,'0');
};
position.onchange = () => {
  scrubbing = false;
  seek(Number(position.value));
};
position.onpointercancel = () => {
  scrubbing = false;
  cancelAnimationFrame(animation);
  show();
};
window.addEventListener('keydown',e=>{
  if (e.altKey || e.ctrlKey || e.metaKey || e.repeat || e.target.tagName==='SELECT') return;
  if (e.key.toLowerCase()==='a') choose(0);
  if (e.key.toLowerCase()==='b') choose(1);
  if (e.code==='Space' && e.target.tagName!=='BUTTON') { e.preventDefault(); toggle(); }
});
window.addEventListener('resize',wave);
window.addEventListener('pagehide',pause);
$('#save').onclick = () => {
  const index = $('#stem').selectedIndex;
  const data = Print.wave(Print.pair(takes[version].pcm,index));
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([data],{type:'audio/wav'}));
  link.download = 'Afterimage-'+(version ? 'B-Felt':'A-Glass')+'-'+Print.names[index]+'.wav';
  link.click();
  setTimeout(()=>URL.revokeObjectURL(link.href),30000);
};
try {
  const engine = Print.engine(Uint8Array.from(atob('/*WASM*/'),c=>c.charCodeAt(0)));
  takes = [0,1].map(v=>Print.bounce(engine,v));
  $('#info').textContent = engine.print_rows()+' events · Both rendered here in '+
    Math.round(takes[0].ms+takes[1].ms)+' ms with WebAssembly';
  $('#play').disabled = $('#save').disabled = false;
  choose(0);
  show();
  document.body.dataset.ready = 'true';
} catch (error) {
  $('#info').textContent = 'Could not render. Open the downloaded file in a browser with WebAssembly.';
  throw error;
}
