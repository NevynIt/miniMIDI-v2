'use strict';
const $=s=>document.querySelector(s),all=s=>[...document.querySelectorAll(s)];
const native=!!window.Pocket,apc=$('apc-key-25'),sound=$('#sound'),say=s=>$('#notice').textContent=s;
const pages=['MIDI','Audio','Mixer','Scenes','Steps','Play','Voice','Files','FX','Macros','Edit','32 steps','Pages','Name'];
const hints=['Rows from the top • Keys, Guest, Seq, USB, Pads. Columns run from Kit to Organ.','Rows • Main, Cue, Print, X in, Y in. Tap a connection to toggle it.','Pick a track, then use Mixer for levels.','Launch a pattern. Each column is a track, each row a scene.','Tap a step to edit it. Use 32 steps for the longer view.','Choose a kit on the top row. Play drums on the other four.','Rows • Track, program, tone, attack and release.','Session slots are temporary. Closing the player discards edits.','Choose a chain and change its processing.','Trigger a macro from the panel.','Edit patterns and steps.','Pick a track above the 32 steps.','Tap a lit pad to change page.','Use the APC to edit a name.'];
const parts=['Kit','Bass','Reed','Pad','Lead','Bell','Pluck','Organ'];
const colors=['#fa918f','#ffb76a','#80eaca','#949afa','#83d7fd','#eaa2ee','#f7da8d','#add9a5'];
let ac,node,active=false,busy=false,view=0,mode=0,page=-1,oct=4,previous=[],bank,chosen=4,selection=0;
const held=new Set(),pads=[],sliders=[],mute=[];
$('#engine').textContent=native?'Native · 48 kHz':'WASM · 48 kHz';
$('#device').textContent='Touch • stereo';
if(native||location.protocol==='file:'){$('#logo').href='#';$('#logo').ariaLabel='miniMIDI Play';$('#logo').onclick=e=>{e.preventDefault();tab(0)}}
function encode(a){let s='';for(let i=0;i<a.length;i+=8192)s+=String.fromCharCode(...a.subarray(i,i+8192));return btoa(s)}
function send(x){
  if(!active){say('Enable sound first, then play.');return}
  if(native)Pocket.event(x);else node.port.postMessage(x);
}
function midi(port,status,n,v){send(port<<24|status<<16|n<<8|v)}
const panel=(n,on)=>midi(1,on?144:128,n,on?127:0);
function pulse(n){panel(n,true);panel(n,false)}
function cancel(){
  for(const off of [...held])off();
  apc.releaseAll();
  if($('#shift').ariaPressed==='true')shift(false);
}
function paused(reason){
  active=false;sound.classList.remove('on');sound.textContent='Enable sound';
  $('#meter i').style.width='0';$('#state').textContent='Standby';
  mode=0;previous=[];$('#play').textContent='▶ Band';say(reason);
}
function publish(){
  if(!bank)return;
  if(native){if(!Pocket.load(encode(new Uint8Array(bank.buffer))))throw Error('Sample rejected')}
  else if(node)node.port.postMessage(bank);
}
async function toggle(){
  if(busy)return;busy=true;
  try{
    if(active){
      cancel();
      if(native)Pocket.enable(false);else{node.port.onmessage=null;node.disconnect();node=null;await ac.close();ac=null}
      paused('Muted. Enable sound to start a fresh session.');return;
    }
    previous=[];page=-1;
    if(native)Pocket.enable(true);
    else{
      ac=new AudioContext({sampleRate:48000,latencyHint:'interactive'});
      await ac.resume();
      if(!ac.audioWorklet)throw Error('Open the file in Chrome or serve it over HTTPS.');
      const url=location.protocol==='file:'?'data:text/javascript;base64,'+btoa(WORKER):URL.createObjectURL(new Blob([WORKER],{type:'text/javascript'}));
      try{await ac.audioWorklet.addModule(url,{credentials:'omit'})}finally{URL.revokeObjectURL(url)}
      const module=await WebAssembly.compile(Uint8Array.from(atob(WASM),c=>c.charCodeAt(0)));
      node=new AudioWorkletNode(ac,'pocket',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{module}});
      node.port.onmessage=({data})=>frameIn(...data);
      node.onprocessorerror=()=>{if(active)toggle().then(()=>say('Audio stopped. Enable sound to retry.'))};
      node.connect(ac.destination);
    }
    active=true;publish();sound.textContent='Mute';sound.classList.add('on');
    if(selection)send(0x03010000|selection-1<<8);
    if(view===1||view===2)send(0x03000000|chosen<<8);
    say('Ready • Play a key or start the band.');
  }catch(err){if(ac)await ac.close();ac=node=null;paused(err.message)}
  finally{busy=false}
}
sound.onclick=toggle;
$('#demo').onclick=()=>{cancel();send(-2)};
$('#play').onclick=()=>pulse(91);
$('#stop').onclick=()=>{cancel();pulse(81)};
$('#panic').onclick=()=>{cancel();selection=0;send(-1);if(active)say('Reset • Session edits cleared.')};
function updatePage(p){
  page=p;if(p<12)chosen=p;
  for(const s of all('.pages'))s.value=p;
  $('#hint').textContent=hints[p]||'';
  pads.forEach((b,i)=>{b.textContent=p===12?pages[i]||'':p===11&&i<8?parts[i].slice(0,3):p===11?i-7:p===5&&i<8?'K'+(i+1):i+1});
}
function frameIn(s,data,usb,underruns){
  if(!active)return;
  const f=typeof data==='string'?Uint8Array.from(atob(data),c=>c.charCodeAt(0)):data;
  const m=s>>>28,p=(s>>>16)&255;
  if(p!==page)updatePage(p);
  if(m!==mode){mode=m;$('#play').textContent=m===1?'Ⅱ Pause':'▶ Band';say(['Ready • Play a key or start the band.','Band playing • Try a chord.','Eight bars • Stop to edit or play live.','Panic • Press Band to resume.'][m])}
  $('#state').textContent=(m===2?'Bar '+((s>>24)&15)+' / 8':m===1?'Playing':'Live')+' · '+pages[p];
  $('#meter i').style.width=Math.min(100,(s&65535)/210)+'%';
  if(native)$('#device').textContent=(usb.startsWith('Connect')?'Touch':usb)+' · '+underruns+' underruns';
  for(let i=0;i<165;i+=3){
    if(previous[i]===f[i]&&previous[i+1]===f[i+1]&&previous[i+2]===f[i+2])continue;
    const n=f[i+1];apc.receive(apc.ports.feedback,[f[i],n,f[i+2]]);
    if(n<40){
      const b=pads[(4-(n>>3))*8+n%8],led=apc.led(n);
      b.classList.toggle('lit',!!led);
      b.style.setProperty('--led',led?led.color:'#252d35');
    }
    if(n===93)$('#rec').classList.toggle('on',!!f[i+2]);
  }
  if(!previous.length || f.subarray(175).some((v,i)=>v!==previous[175+i])){
    apc.setKeyLights(f.subarray(175));
    lightManual();
  }
  if(f[165]!==previous[165])selectMask(f[165]);
  sliders.forEach((r,i)=>{
    if(!r.drag){r.value=f[167+i];r.nextElementSibling.value=r.value}
    mute[i].setAttribute('aria-pressed',String(!!(f[166]&1<<i)));
    mute[i].classList.toggle('on',!!(f[166]&1<<i));
  });
  previous=f;
}
let centerWrap;
function tab(i){
  cancel();view=i;
  lightManual();
  all('nav button').forEach((b,j)=>b.classList.toggle('current',i===j));
  all('main section').forEach((s,j)=>s.hidden=i!==j);
  if(i===5)centerWrap();
  $('#manual').hidden=i!==0&&i!==4;
  $('#keylabel').textContent=i===4?'Sample keys':'Keyboard';
}
all('nav button').forEach((b,i)=>b.onclick=()=>tab(i));
window.addEventListener('blur',cancel);
document.addEventListener('visibilitychange',()=>{if(document.hidden){cancel();if(!native&&active&&!picking)toggle()}});
apc.addEventListener('midioutput',e=>{const {cable,bytes}=e.detail;midi(cable,...bytes)});
$('#zoom').onclick=()=>{$('#zoom').textContent=$('#panelbox').classList.toggle('big')?'Fit':'Enlarge'};
for(const s of all('.pages')){
  pages.forEach((p,i)=>{let o=new Option(p,i);o.disabled=i>=12;s.add(o)});
  s.onchange=()=>{cancel();chosen=+s.value;if(active)send(0x03000000|chosen<<8);else updatePage(chosen)};
}
function shift(on){$('#shift').ariaPressed=String(on);panel(98,on)}
$('#shift').onclick=()=>shift($('#shift').ariaPressed!=='true');
$('#rec').onclick=()=>pulse(93);
function button(parent,name){
  let b=document.createElement('button');b.textContent=name;$(parent).append(b);return b
}
function hold(b,begin){
  let off;
  function down(){
    if(off)return;
    const end=begin();b.classList.add('down');
    off=()=>{held.delete(off);off=null;b.classList.remove('down');end()};
    held.add(off);
  }
  b.onpointerdown=e=>{if(e.button!==0||off)return;e.preventDefault();b.setPointerCapture(e.pointerId);down()};
  b.onpointerup=b.onpointercancel=b.onlostpointercapture=()=>{if(off)off()};
  b.onkeydown=e=>{if(e.key===' '||e.key==='Enter'){e.preventDefault();down()}};
  b.onkeyup=b.onblur=()=>{if(off)off()};
  b.oncontextmenu=e=>e.preventDefault();
}
for(let i=0;i<40;i++){
  const n=(4-(i>>3))*8+i%8,b=button('#padgrid',i+1);pads.push(b);
  hold(b,()=>{panel(n,true);return ()=>panel(n,false)});
}
function notes(intervals){
  const port=view===4?2:0,ns=intervals.map(k=>k+12*(oct+1));
  ns.forEach(n=>midi(port,144,n,102));
  return ()=>ns.forEach(n=>midi(port,128,n,0));
}
for(const [name,keys] of [['Dm7',[2,5,9,12]],['G7',[-5,-1,2,5]],['Cmaj7',[0,4,7,11]],['Am7',[-3,0,4,7]]])hold(button('#chords',name),()=>notes(keys));
let j=0;
for(let i=0;i<=12;i++){
  const black=[1,3,6,8,10].includes(i),b=button('#keys',black?'':'CDEFGABC'[j]);
  b.ariaLabel=['C','C sharp','D','D sharp','E','F','F sharp','G','G sharp','A','A sharp','B','High C'][i];
  if(black){b.className='sharp';b.style.left=(j*12.5-3.85)+'%'}else ++j;
  hold(b,()=>notes([i]));
}
function lightManual(){
  all('#keys button').forEach((key,i)=>{
    const n=(oct+1)*12+i;
    apc.lightKey(key,view===4 ? ['#87ebc6'] : apc.keyColours(n));
  });
}
function octave(d){oct=Math.max(1,Math.min(7,oct+d));$('#oct').textContent='C'+oct;lightManual()}
$('#plus').onclick=()=>octave(1);$('#minus').onclick=()=>octave(-1);
for(const [i,name] of parts.entries()){
  let b=button('#voices',name);b.style.setProperty('--c',colors[i]);
  b.onclick=()=>{cancel();selection=i+1;if(active)send(0x03010000|i<<8);else selectMask(1<<i)};
  const div=document.createElement('div');div.className='slider';
  div.innerHTML='<span>'+name+'</span><input aria-label="'+name+' level" type="range" min="0" max="127"><output></output><button>Mute</button>';
  $('#mix').append(div);
  const r=div.children[1],muteBtn=div.children[3];sliders.push(r);mute.push(muteBtn);
  r.onpointerdown=()=>r.drag=true;r.onpointerup=r.onpointercancel=()=>r.drag=false;
  r.oninput=()=>{div.children[2].value=r.value;midi(3,2,i,+r.value)};
  muteBtn.onclick=()=>midi(3,3,i,muteBtn.classList.contains('on')?0:1);
}
function selectMask(mask){
  if(!active){
    apc.setKeyLights(()=>colors.filter((_,i)=>mask&1<<i));
    lightManual();
  }
  const names=parts.filter((_,i)=>mask&1<<i);
  $('#voice').textContent=names.length===1?names[0]:names.length?names.length+' layers':'Unpatched';
  $('#part').textContent=names.length===1?'0'+(parts.indexOf(names[0])+1):'MIDI';
  all('#voices button').forEach((b,i)=>b.classList.toggle('on',!!(mask&1<<i)));
  $('#pattern').innerHTML=Array.from({length:30},(_,i)=>{
    const h=5+51*Math.abs(Math.sin(i*.22+.25)*Math.cos(i*.51+mask));
    return '<rect width="3.6" rx="1.8" y="'+(65-h)/2+'" height="'+h+'" x="'+(i*6+1)+'"/>'
  }).join('');
}
updatePage(chosen);selectMask(4);
function decodeWav(bytes){
  const v=new DataView(bytes),id=p=>v.getUint32(p,false),u=p=>v.getUint16(p,true),l=p=>v.getUint32(p,true);
  if(bytes.byteLength<44||id(0)!==0x52494646||id(8)!==0x57415645)throw Error('Choose a RIFF WAV file.');
  let fmt,data,size;
  for(let p=12;p+8<=v.byteLength;){
    const len=l(p+4);
    if(p+8+len>v.byteLength)throw Error('Incomplete WAV data.');
    if(id(p)===0x666d7420&&len>=16)fmt=p+8;
    if(id(p)===0x64617461){data=p+8;size=len;break}
    p+=8+len+(len&1);
  }
  if(!fmt||!data||u(fmt)!==1)throw Error('Use an uncompressed PCM WAV.');
  const ch=u(fmt+2),rate=l(fmt+4),step=u(fmt+12),width=u(fmt+14)/8;
  if(![1,2].includes(ch)||![2,3].includes(width)||step!==ch*width||rate<8000||rate>192000||size%step)throw Error('Use mono or stereo 16 or 24-bit PCM WAV.');
  const n=size/step,N=Math.floor(n*48000/rate);
  if(N<2||N>960000)throw Error('Choose a WAV between one millisecond and 20 seconds.');
  const out=new Int16Array(N);
  function read(i){
    const p=data+i*step+width-2,a=v.getInt16(p,true);
    return ch===1?a:(a+v.getInt16(p+width,true))*.5;
  }
  for(let i=0;i<N;i++){
    const x=i*rate/48000,j=Math.floor(x);
    out[i]=read(j)*(1-x+j)+read(Math.min(j+1,n-1))*(x-j);
  }
  return out;
}
function sample(name,data){
  const old=bank;
  bank=data;
  try{publish()}catch(e){bank=old;throw e}
  $('#duration').textContent=(data.length/48000).toFixed(2)+' s';
  $('#filename').textContent=name;
  let wave='';
  for(let x=0;x<900;x+=4){
    let h=1;
    for(let i=Math.floor(x*data.length/900);i<(x+4)*data.length/900;++i)h=Math.max(h,Math.abs(data[i])/430);
    wave+='M'+(x+1.5)+' '+(78-h)+'v'+(2*h);
  }
  $('#wave path').setAttribute('d',wave);
}
sample('Glass pluck',Int16Array.from({length:96000},(_,i)=>{
  let w=i*2*Math.PI*261.626/48000;
  return 17800*Math.exp(-i/17900)*Math.min(i/160,1)*(Math.sin(w)+.48*Math.sin(2.005*w)+.20*Math.sin(4.01*w))
}));
let picking=false;
$('#import').onclick=()=>{picking=true;$('#file').click()};
window.addEventListener('focus',()=>{picking=false});
$('#file').onchange=async e=>{
  picking=false;const file=e.target.files[0];e.target.value='';
  if(!file)return;
  try{
    if(file.size>25000000)throw Error('Choose a WAV up to 20 seconds long.');
    sample(file.name,decodeWav(await new Promise((ok,fail)=>{const reader=new FileReader();reader.onload=()=>ok(reader.result);reader.onerror=()=>fail(Error('Unable to read this file.'));reader.readAsArrayBuffer(file)})));
    say(active?'Loaded • Play the sample below.':'Loaded • Enable sound to play.');
  }catch(err){say(err.message)}
};
/* WRAP_UI */
if(location.pathname.includes('/p85-wrap/') || location.hash==='#p85' || document.body.hasAttribute('data-piano'))tab(5);
window.addEventListener('blur',()=>window.wrapReset && window.wrapReset());
if(native)Pocket.ready();
