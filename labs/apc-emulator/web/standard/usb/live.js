import {simulator,pico,frames,rate,lamps,lamp} from './io.js';
import {ports} from './ports.js';
import {views,address,describe,kitKeys} from './labels.js';
const $=id=>document.getElementById(id);
const apc=$('apc');
const webOnly=new URLSearchParams(location.search).get('mode')==='web';
if(webOnly){
 $('usb').hidden=$('setup').hidden=true;
 $('webHelp').hidden=false;
 document.querySelector('.actions').classList.add('webOnly');
}
let context,gain,muted=true,player,inFlight,paused=true,last,model,queue=[],next=0,timer;
let peak=0,cost=0,drops=0,stamp=0,held=false,remote=false;
const report=message=>{$('error').textContent=message;$('error').hidden=!message};
const captions=initCaptions(apc,$('labels'),{
 address,controls:()=>model.controls,repaint:()=>{if(last)paint(last,true)},
 preference:()=>{try{return localStorage.getItem('minimidi.apc.live.labels')}catch{return null}}
});
const paintKit=kitKeys(apc);
const midi=ports($,send,report);
function send(cable,bytes){
 if(paused)return;
 if(queue.length>=960){
   queue=[{cable:1,bytes:[144,81,127]}];report('Input queue full. Notes stopped.');return;
 }
 queue.push({cable,bytes,at:performance.now()});
 if(queue.length===1&&!muted)queueMicrotask(pump);
}
function batch(){
 const events=[];
 let at,pressed;
 for(const event of queue){
   if(events.length===240)break;
   const {cable,bytes}=event;
   const [status,n,v]=bytes,kind=status&240;
   if(cable!==1&&(kind===144||kind===128)){
     const key=(cable<<8)|n;
     if(kind===144&&v){
       at??=event.at;
       (pressed??=new Set()).add(key);
     }else if(pressed?.has(key)){
       // Give a short tap at least one audible block before its release.
       break;
     }
   }
   events.push(cable,...bytes);
 }
 queue.splice(0,events.length/4);
 return {events,at};
}
function tap(n){send(1,[144,n,127]);send(1,[128,n,0])}
const tabs=views.map((title,i)=>{
 const b=document.createElement('button');
 b.textContent=title;
 b.onclick=()=>{
   if(i===7){
     if(!last?.[55])tap(98);
     tap(address(6));
   }else if(i>1)tap(63+i);
   else{tap(64);if(last?.[41]!==i)tap(85)}
 };
 $('nav').append(b);return b;
});
function paint(m,force=false){
 // Byte 63 is the number of held keys. A key alone changes no pad labels.
 if(!force&&last&&last.every((v,i)=>i===63||v===m[i])){last=m;return}
 model=describe(m);
 paintKit(m);
 for(const n of lamps)if(force||last?.[n]!==m[n])apc.receive(1,lamp(n,m[n]));
 last=m;
 const {slot,poly,active,bpm,hint,labels,view}=model;
 tabs.forEach((b,i)=>b.setAttribute('aria-pressed',String(i===view&&!m[55])));
 $('part').textContent='Slot '+padNumber(slot)+' · '+poly+' notes';
 $('layers').textContent=active.join(' + ')||'No registers';
 $('bpm').textContent=bpm+' BPM';
 $('hint').textContent=hint;
 for(let i=0;i<40;++i)captions.paintPad(i,{name:labels[i]||''},labels[i]);
 captions.controls();
}
async function audio(){
 if(!context){
   context=new AudioContext({latencyHint:'interactive'});
   context.onstatechange=pump;
   gain=context.createGain();gain.gain.value=0;gain.connect(context.destination);
 }
 await context.resume();
 gain.gain.setTargetAtTime(muted?0:.6,context.currentTime,.004);
 $('sound').textContent=muted?'Enable sound':'Mute sound';
 pump();
}
$('sound').onclick=()=>{muted=!muted;audio().catch(e=>report(e.message))};
function panic(){
 apc.releaseAll();queue=[];tap(81);
 held=false;$('hold').setAttribute('aria-pressed','false');
}
$('hold').onclick=()=>{
 held=!held;
 for(const n of [60,64,67])send(0,[held?144:128,n,held?92:0]);
 $('hold').setAttribute('aria-pressed',String(held));
};
$('panic').onclick=panic;
apc.addEventListener('midioutput',e=>send(e.detail.cable,e.detail.bytes));
window.addEventListener('keydown',e=>{if(e.key==='Escape')panic()});
let audioClock=false;
function now(){
 // A newly enabled or resumed AudioContext has a different time origin.
 // Discard the old deadline before computing how long to wait.
 const running=context?.state==='running';
 if(running!==audioClock){audioClock=running;next=0}
 return running?context.currentTime:performance.now()/1000;
}
function showTiming(at,started){
 const end=performance.now();
 const queued=Math.max(0,next-context.currentTime)*1000;
 const row=$(last?.[63]?'addedKey':'firstKey');
 const values=[started-at,end-started,queued,end-at+queued];
 values.forEach((v,i)=>{row.cells[i+1].textContent=v.toFixed(1)});
}
function playPacket(bytes,at,started){
 const pcm=new Int16Array(bytes.buffer,bytes.byteOffset+392,frames);
 cost=Math.max(cost,new DataView(bytes.buffer,bytes.byteOffset).getUint32(4,true));
 const canPlay=context?.state==='running'&&!muted;
 const buffer=canPlay?context.createBuffer(1,frames,rate):null;
 const channel=buffer?.getChannelData(0);
 for(let i=0;i<frames;i++){
   peak=Math.max(peak,Math.abs(pcm[i]));
   if(channel)channel[i]=pcm[i]/32768;
 }
 const t=now();
 if(!next||next<t||next>t+.1){
   if(next&&next<t&&canPlay)drops++;
   next=t+(remote ? .018 : .012);
 }
 if(buffer){
   const src=context.createBufferSource();
   // Touch browsers can defer JS timers on the first finger down. Refill
   // from completed audio blocks too, even when those blocks were silent.
   src.onended=pump;
   src.buffer=buffer;src.connect(gain);src.start(next);
   if(at!=null)showTiming(at,started);
 }
 next+=frames/rate;
 const m=bytes.slice(8,136);
 midi.feedback(m,bytes.subarray(136,264),bytes.subarray(264,392));
 paint(m);
 if(performance.now()-stamp>120){
   stamp=performance.now();
   $('meter').firstElementChild.style.width=Math.min(100,peak*100/32767)+'%';
   $('stats').textContent=(remote?cost+' µs peak · ':'')+'48 kHz · '+(drops?drops+' audio gaps':'512 frames');
   cost=peak=0;
 }
}
async function refill(until){
 // Up to two local packets cover the 19 ms window. Keep USB requests serial.
 for(let i=0;i<2;++i){
   const {events,at}=batch();
   const started=performance.now();
   const bytes=await player.tick(events);
   if(paused)return;
   playPacket(bytes,at,started);
   if(remote||next>=until)return;
 }
}
function pump(){
 if(paused||inFlight)return;
 clearTimeout(timer);
 // Keep a short local queue. The serial player also needs round-trip time.
 const until=now()+(remote ? .027 : .019);
 const delay=(next-until)*1000;
 // A first key can use the next block immediately, even while the output
 // clock is warming up. Never let a burst of input build an unbounded queue.
 const input=queue[0];
 const firstKey=input&&input.cable!==1&&(input.bytes[0]&240)===144&&input.bytes[2]&&!last?.[63];
 const wake=firstKey&&!remote&&audioClock&&!muted;
 if(delay>(wake ? 1000*frames/rate : 1)){timer=setTimeout(pump,delay);return}
 inFlight=refill(until).catch(e=>{
   paused=true;report(e.message);
   if(remote)setTimeout(()=>switchPlayer(null),0);
 }).finally(()=>{
   inFlight=null;
   if(!paused)timer=setTimeout(pump,0);
 });
}
const build=/^#build=([0-9a-f-]+)$/.exec(location.hash);
function compiled(key){
 return new Promise((resolve,reject)=>{
   const channel=new BroadcastChannel('apc-'+key);
   const timeout=setTimeout(()=>{
     channel.close();
     reject(Error('Build expired. Use Play build on APC again from the editor.'));
   },5000);
   channel.onmessage=({data})=>{
     if(!(data instanceof Uint8Array))return;
     clearTimeout(timeout);channel.close();resolve(data);
   };
   channel.postMessage('ready');
 });
}
const wasm=build?compiled(build[1]):fetch('instrument.wasm').then(r=>{if(!r.ok)throw Error('Missing instrument binary. Reload the page.');return r.arrayBuffer()});
async function switchPlayer(port){
 clearTimeout(timer);paused=true;$('usb').disabled=true;
 try{
   await inFlight;
   await player?.close().catch(()=>{});
   player=null;
   if(port)player=await pico(port);
 }catch(e){report(e.message+' Check the installed APC Live UF2.')}
 finally{
   remote=!!player;
   if(!player)player=await simulator(await wasm);
   $('engine').textContent=build&&!remote?'Local build · WASM':player.name;
   $('usb').textContent=remote?'Disconnect Pico':'Connect Pico';
   $('usb').disabled=false;
   $('renderLabel').textContent=remote?'USB':'Render';
   for(const cell of document.querySelectorAll('.timing td'))cell.textContent='—';
   queue=[];last=null;next=drops=0;held=false;$('hold').setAttribute('aria-pressed','false');
   paused=false;pump();
 }
}
if(!webOnly)$('usb').onclick=async()=>{
 report('');
 if(remote)return switchPlayer(null);
 if(!navigator.serial){$('setup').open=true;return report('Web Serial is unavailable. Use desktop Chromium to connect a Pico.')}
 try{const port=await navigator.serial.requestPort();await switchPlayer(port)}
 catch(e){if(e.name!=='NotFoundError')report(e.message)}
};
window.addEventListener('pagehide',()=>{
 panic();paused=true;clearTimeout(timer);midi.clear();
 Promise.resolve(inFlight).finally(()=>player?.close().catch(()=>{}));
});
window.addEventListener('pageshow',e=>{if(e.persisted)location.reload()});
document.addEventListener('visibilitychange',()=>{if(document.hidden)panic()});
switchPlayer(null).catch(e=>{$('engine').textContent='Unavailable';report(e.message)});
