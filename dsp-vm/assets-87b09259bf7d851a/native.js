const el = id => document.getElementById(id);
const main = document.querySelector("main");
const canvas = document.querySelector("canvas");
const plot = canvas.getContext("2d");
const chords = [...el("chords").children];
const {takes, missed} = JSON.parse(el("observations").textContent);
const worker = new Worker(new URL("native-worker.js",import.meta.url));
let running = false, audio, generation = 0, queuedUntil = 0, timer, awaiting = false;
let waveform, active = 1, standby = 0, current = 0;
const names = ["Empty","Glass","Wire","Wire · PIC"];
function say(text, bad=false) {
  el("feedback").textContent = text;
  el("feedback").classList.toggle("bad",bad);
}
function show(data) {
  const {pcm, action, error, frames} = data;
  waveform = pcm;
  active = data.active;
  standby = data.standby;
  const glass = active === 1;
  main.dataset.slot = glass?"A":"B";
  el("live").textContent = names[active]+" · Slot "+main.dataset.slot;
  el("count").textContent = frames.toLocaleString("en-US")+" frames";
  el("slotA").classList.toggle("active",glass);
  el("slotB").classList.toggle("active",!glass);
  el("slotA").querySelector("i").textContent = glass?"Active":"Ready";
  el("slotB").querySelector("i").textContent = glass?(standby?"Ready":"Free"):"Active";
  el("slotB").querySelector("strong").textContent = names[glass?standby:active];
  el("file").disabled = el("stage").disabled = !glass;
  el("swap").disabled = !standby;
  el("swap").textContent = glass?"Swap to Wire →":"← Back to Glass";
  if (main.inert) {
    main.inert = false;
    say("Load Wire into B, then swap. Glass keeps playing while you load.");
  } else if (error) {
    const why = error===2?"Cortex-M0+ needs a different chip":error===3?"Wrong floating-point ABI":"Module unavailable";
    say(why+". "+names[active]+" stays active.",true);
  } else if (action==="swap") {
    say(glass?"Glass restored. The chord kept its phase.":"Wire is live. Move bite, then swap back without a new attack.");
  } else if (action) {
    say(standby===2?"Wire is ready. One table address moved into B.":"Wire is ready. Its relative address works in either slot.");
  }
  draw();
}
function draw() {
  if (!waveform) return;
  const scale = Math.min(2,window.devicePixelRatio || 1);
  const w = canvas.width = Math.round(canvas.clientWidth*scale);
  const h = canvas.height = Math.round(canvas.clientHeight*scale);
  plot.strokeStyle="#263335"; plot.lineWidth=1;
  plot.beginPath();
  for(let i=1;i<12;i++){plot.moveTo(w*i/12,0);plot.lineTo(w*i/12,h);}
  for(let i=1;i<6;i++){plot.moveTo(0,h*i/6);plot.lineTo(w,h*i/6);}
  plot.stroke();
  const c = active===1?"#89edc4":"#c5afff";
  plot.lineWidth=1.35*scale; plot.strokeStyle=c;
  plot.beginPath();
  const end=waveform.length-1;
  for(let i=0;i<=end;i++){
    const y=h*(.5-waveform[i]/11200);
    plot.lineTo(w*i/end,y);
  }
  plot.stroke();
  plot.lineTo(w,h/2); plot.lineTo(0,h/2); plot.fillStyle=c+"26"; plot.fill();
}
window.addEventListener("resize",draw);
// Every render advances the guest. Apply input on the next requested audio
// buffer so moving a knob cannot silently discard samples from the middle.
const pending=[];
function ask(values) {
  if (!running) return worker.postMessage({...values,ticket:generation});
  const last=pending.at(-1);
  if(values.cc && last?.cc===values.cc) pending.pop();
  pending.push(values);
}
function end() {
  running = false;
  generation++;
  for(const message of pending.splice(0)) ask(message);
  awaiting = false;
  clearTimeout(timer);
  if(audio) audio.close().catch(()=>{});
  audio = null;
  el("listen").textContent="▶ Listen";
}
function pump() {
  clearTimeout(timer);
  if(!running || awaiting) return;
  const delay = queuedUntil-audio.currentTime;
  if(delay>.062) timer=setTimeout(pump,Math.max(3,(delay-.053)*1000));
  else {awaiting=true; worker.postMessage({...pending.shift(),pull:true,ticket:generation});}
}
worker.onmessage = ({data})=>{
  if(!data.pcm) return;
  show(data);
  if(!running || data.ticket!==generation || !data.pull) return;
  awaiting = false;
  const buffer = audio.createBuffer(1,data.pcm.length,48000);
  const out = buffer.getChannelData(0);
  for(let i=0;i<out.length;i++) out[i]=data.pcm[i]/32768;
  const src = audio.createBufferSource();
  src.buffer=buffer;
  src.connect(labSound.output(audio));
  queuedUntil = Math.max(audio.currentTime+.008,queuedUntil);
  src.start(queuedUntil);
  queuedUntil+=buffer.duration;
  pump();
};
worker.onerror=()=>{end();main.inert=true;say("Studio failed to start. Reload the page.",true);};
el("listen").onclick=async()=>{
  if(audio) return end();
  try {
    const ctx = audio = new AudioContext();
    const id=++generation;
    await ctx.resume();
    if(generation!==id) return;
    running=true;
    queuedUntil=0;
    el("listen").textContent="■ Stop";
    pump();
  } catch {end();say("Audio unavailable. The waveform and controls still work.",true);}
};
document.addEventListener("visibilitychange",()=>{if(document.hidden) end();});
function choose(i) {
  if(i===current) return;
  current=i;
  chords.forEach((b,k)=>b.setAttribute("aria-pressed",k===i));
  ask({chord:i});
}
chords.forEach((b,i)=>b.onclick=()=>choose(i));
window.addEventListener("keydown",e=>{
  if(main.inert || e.ctrlKey || e.metaKey || e.altKey || e.repeat || e.target.matches("select")) return;
  const i=["KeyA","KeyS","KeyD","KeyF"].indexOf(e.code);
  if(i>=0) choose(i);
});
for (const [id,cc] of [["colour",74],["bite",71]]) {
  el(id).oninput=()=>{
    el(id+"Value").textContent=el(id).value;
    ask({cc,value:+el(id).value});
  };
}
el("stage").onclick=()=>ask({action:el("file").value});
el("swap").onclick=()=>ask({action:"swap"});
function measure(n) {
  const [peak,slow,late,slots]=takes[n];
  for(const b of el("poly").children) b.setAttribute("aria-pressed",b.textContent===n);
  el("peak").textContent=peak+" µs";
  const fill=el("meter").firstElementChild;
  fill.style.width=peak/8.5+"%";
  fill.style.background=late?"#ff9292":slow?"var(--gold)":"var(--mint)";
  el("timing").textContent=late?
    late+" missed deliveries. Stopped after "+slots.toLocaleString("en-US")+" blocks.":
    (slow?slow+" long block"+(slow>1?"s":""):"Four swaps")+" · All 3,300 blocks delivered on time.";
}
for(const n of Object.keys(takes)) {
  const b=document.createElement("button");
  b.textContent=n;
  b.onclick=()=>measure(n);
  el("poly").append(b);
}
measure("30");
el("lead").oninput=()=>{
  const n=+el("lead").value;
  el("blocks").textContent=n+(n===1?" block":" blocks");
  el("ms").textContent=(n*2/3).toFixed(2)+" ms";
  el("misses").textContent=missed[n-1].toLocaleString("en-US");
};
el("lead").oninput();
