import {simulator,pico,frames,rate,lamps,lamp} from './io.js';
import {ports} from './ports.js';
import {views,address,describe} from './labels.js';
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
const midi=ports($,send,report);
function send(cable,bytes){
 if(paused)return;
 if(queue.length>=3840){
   queue=[1,144,81,127];report('Input queue full. Notes stopped.');return;
 }
 queue.push(cable,...bytes);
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
 if(!force&&last&&last.every((v,i)=>v===m[i]))return;
 model=describe(m);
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
   gain=context.createGain();gain.gain.value=0;gain.connect(context.destination);
 }
 await context.resume();
 gain.gain.setTargetAtTime(muted?0:.6,context.currentTime,.004);
 $('sound').textContent=muted?'Enable sound':'Mute sound';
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
const now=()=>context?.state==='running'?context.currentTime:performance.now()/1000;
function playPacket(bytes){
 const t=now();
 const m=bytes.slice(8,136);
 midi.feedback(m,bytes.subarray(136,264),bytes.subarray(264,392));
 paint(m);
 const pcm=new Int16Array(bytes.buffer,bytes.byteOffset+392,frames);
 cost=Math.max(cost,new DataView(bytes.buffer,bytes.byteOffset).getUint32(4,true));
 if(next<t||next>t+.1){
   if(next&&next<t&&context?.state==='running'&&!muted)drops++;
   next=t+.018;
 }
 const canPlay=context?.state==='running'&&!muted;
 const buffer=canPlay?context.createBuffer(1,frames,rate):null;
 const channel=buffer?.getChannelData(0);
 for(let i=0;i<frames;i++){
   peak=Math.max(peak,Math.abs(pcm[i]));
   if(channel)channel[i]=pcm[i]/32768;
 }
 if(buffer){
   const src=context.createBufferSource();
   src.buffer=buffer;src.connect(gain);src.start(next);
 }
 next+=frames/rate;
 if(performance.now()-stamp>120){
   stamp=performance.now();
   $('meter').firstElementChild.style.width=Math.min(100,peak*100/32767)+'%';
   $('stats').textContent=(remote?cost+' µs peak · ':'')+'48 kHz · '+(drops?drops+' audio gaps':'512 frames');
   cost=peak=0;
 }
}
function pump(){
 if(paused)return;
 const delay=(next-now()-.027)*1000;
 if(delay>1){timer=setTimeout(pump,delay);return}
 inFlight=(async()=>{
   try{playPacket(await player.tick(queue.splice(0,240)))}
   catch(e){
     paused=true;report(e.message);
     if(remote)setTimeout(()=>switchPlayer(null),0);
     return;
   }
   if(!paused)timer=setTimeout(pump,0);
 })();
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
 inFlight?.finally(()=>player?.close().catch(()=>{}));
});
window.addEventListener('pageshow',e=>{if(e.persisted)location.reload()});
document.addEventListener('visibilitychange',()=>{if(document.hidden)panic()});
switchPlayer(null).catch(e=>{$('engine').textContent='Unavailable';report(e.message)});
