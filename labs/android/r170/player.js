'use strict';
const $=s=>document.querySelector(s),all=s=>Array.from(document.querySelectorAll(s));
const apc=$('apc-key-25'),pad=$('#strip'),api=window.Crossing;
const sounds=['Tines','Script','Brass','Cascade','Velvet','Kit','Hybrid','Custom'];
const labels=['','Lower','Store','Upper','Preset','Output','Channel','Bank low','Bank high','Voice −','Voice +','Reset pitch','−12','+12','−1','+1','Scale','Value','Arp','Phrase','Drums','Beat','Click','Meter','Tempo','Time','Accent','Page','Kit −','Kit +','Drum','Silent'];
const names=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
const held=new Map();
let state=[],view=0,slot=1,oct=4,layout='',last='',center=true;
function send(op,a=0,b=0,c=0){api.act(op,+a,+b,+c)}
function click(id,fn){$('#'+id).onclick=fn}
function text(e,s){if(e.textContent!==s)e.textContent=s}
function hit(b,on){b.classList.toggle('on',!!on)}
function button(parent,label,fn){
  const b=document.createElement('button');b.textContent=label;
  if(fn)b.onclick=fn;
  $(parent).appendChild(b);return b
}
function hold(b,press){
  b.onpointerdown=e=>{
    if(e.button!==0||held.has(b))return;
    b.setPointerCapture(e.pointerId);
    held.set(b,press());b.classList.add('hit')
  };
  b.onpointerup=b.onlostpointercapture=b.onpointercancel=()=>{
    if(!held.has(b))return;
    const release=held.get(b);held.delete(b);b.classList.remove('hit');release()
  };
  b.oncontextmenu=e=>e.preventDefault();
  b.onclick=e=>{if(!e.detail)press()()}
}
function releaseTouches(){
  for(const key of Array.from(held.keys()))key.onpointerup();
  apc.releaseAll()
}
window.onblur=releaseTouches;
function tab(n){
  releaseTouches();view=n;
  all('nav button').forEach((b,i)=>hit(b,i===n));
  all('section').forEach((s,i)=>s.hidden=n!==i);
  if(n===2)center=true;
  if(n===1)last='';
  window.scrollTo(0,0)
}
all('nav button').forEach((b,i)=>b.onclick=()=>tab(i));
click('brand',()=>tab(0));
click('sound',()=>{releaseTouches();api.sound(!state[1])});
click('start',()=>send(3,1));click('stop',()=>send(3,0));
click('panic',()=>{releaseTouches();send(1)});click('resume',()=>send(2));
function local(s,n){send(12,s,n,101);return ()=>send(12,s,n)}
function note(n){return names[n%12]+(Math.floor(n/12)-1)}
let white=0;
for(let i=0;i<=12;i++){
  const sharp=names[i%12].length>1;
  const b=button('#manual',sharp?'':names[i%12]);
  if(sharp){b.className='sharp';b.style.left=(white*12.5-4)+'%'}else white++;
  hold(b,()=>local(slot,(oct+1)*12+i))
}
click('down',()=>oct=Math.max(0,oct-1));click('up',()=>oct=Math.min(8,oct+1));
for(let i=1;i<=16;i++)button('#slots',i,()=>{slot=i;updateLimits()});
function updateLimits(){
  $('#min').value=state[271+slot];$('#max').value=state[287+slot];
  if(state[255+slot]<7)$('#instrument').value=state[255+slot]
}
sounds.slice(0,7).forEach((s,i)=>$('#instrument').add(new Option(s,i)));
click('load',()=>send(10,slot,-1));click('unload',()=>send(10,slot,-2));
click('apply',()=>send(10,slot,$('#instrument').value));click('solo',()=>send(10,slot,-1,1));
click('limits',()=>send(11,slot,$('#min').value,$('#max').value));
'MIDI|Audio|Mixer|Scenes|Steps|Play|Device|Files|FX|Macros|Edit|32 steps|Pages|Name|Library'.split('|').forEach((s,i)=>$('#page').add(new Option(s,i)));
$('#page').onchange=e=>send(19,0,e.target.value);
apc.addEventListener('midioutput',e=>send(102+e.detail.cable,...e.detail.bytes));
for(let i=0;i<32;i++)button('#steps',i+1,()=>send(6,i));
click('commands',()=>send(14,!state[24]));click('pedal',()=>send(15,!state[25]));
click('lights',()=>send(16,!state[38]));click('kit',()=>send(10,10,-1));
click('release',()=>{releaseTouches();send(18)});
click('split',()=>{send(10,1,-1);send(10,2,-1)});
click('remember',()=>api.profile(+$('#profileId').value,true));
click('restore',()=>api.profile(+$('#profileId').value,false));
click('profile',()=>send(17,$('#count').value,$('#pedals').value,$('#divide').value));
click('record',()=>send(25,state[11]));click('seek',()=>send(6,0));
click('print',()=>send(7,$('#seconds').value));click('loop',()=>send(5,1));
click('halt',()=>send(5,0));click('dub',()=>send(8));click('undo',()=>send(9));
click('streams',()=>send(4,3));click('free',()=>send(4,0));
hold($('#wood'),()=>local(15,60));hold($('#dusk'),()=>local(16,60));
$('#background').onchange=e=>api.background(e.target.checked);
click('assign',()=>api.assign(+$('#id').value,+$('#role').value));
click('route',()=>{
  let mask=0;
  if($('#mask').value.trim())for(const item of $('#mask').value.split(',')){
    const n=Number(item);
    if(!Number.isInteger(n)||n<1||n>16){alert('Use destinations 1 to 16');return}
    mask|=1<<(n-1)
  }
  send(+$('#direction').value,$('#channel').value,mask)
});
click('thru',()=>send(23,0,1));click('noThru',()=>send(23));
click('mix',()=>send(24,$('#path').selectedIndex,Math.round(+$('#gain').value*2.56)));
function file(op,dest=0,bank='',preset=0){releaseTouches();api.file(op,+dest,bank,+preset)}
click('factory',()=>file(0));click('save',()=>file(1,$('#store').value));
click('recall',()=>file(2,$('#store').value));click('boot',()=>file(3));
click('open',()=>file(4));click('export',()=>file(5));
click('wave',()=>file(4,$('#target').value));
click('library',()=>file(4,$('#target').value,$('#bank').value,$('#preset').value));
function piano(s){
  const code=s.slice(20,24).join();
  if(layout!==code){
    releaseTouches();layout=code;center=true;
    pad.textContent='';
    $('#count').value=s[21];$('#divide').value=s[22];$('#pedals').value=s[23];
    for(let i=0;i<s[21];i++){
      const n=s[20]+i,b=button('#strip',note(n));
      if(names[n%12].length>1)b.classList.add('sharp');
      if(n===s[22])b.classList.add('split');
      hold(b,()=>{send(13,n,102);return ()=>send(13,n)})
    }
  }
  for(let i=0;i<s[21];i++){
    const b=pad.children[i],r=s[136+i]>>8,num=s[136+i]&255,k=s[48+i];
    const label=labels[r]+([4,19,21,24,25,26].includes(r)?' '+(num+1):r===16||r===30?' '+num:'');
    text(b,r?label:note(i+s[20]));
    b.style.setProperty('--c',(k&0xffffff)?'#'+(k&0xffffff).toString(16).padStart(6,'0'):'transparent');
    b.classList.toggle('hit',!!(k>>24)||held.has(b))
  }
  if(center){
    const rail=$('#rail');
    rail.scrollLeft+=$('.split').getBoundingClientRect().left-rail.getBoundingClientRect().left-rail.clientWidth/2;center=false
  }
  text($('#hands'),(s[26]?'Upper':'Lower')+' selected · programs '+s[39]+' / '+s[40]+' · split '+note(s[22])+(s[28]?' · Click':'')+(s[29]?' · Drums':''));
  hit($('#commands'),s[24]);hit($('#pedal'),s[25]);hit($('#lights'),s[38])
}
function paint(){
  if(document.hidden)return;
  const [s,lamps,peak,underruns,msg,usb,background]=JSON.parse(api.snapshot());
  const first=!state.length;state=s;
  if(first)updateLimits();
  text($('#sound'),s[1]?'Mute sound':'Enable sound');
  $('#level i').style.width=Math.min(100,peak/120)+'%';
  text($('#notice'),msg);hit($('#start'),s[6]);hit($('#resume'),s[2]);
  text($('#stats'),'48 kHz stereo · '+s[5]+'/6 voices · '+s[4]+'/3 pages · '+underruns+' underruns');
  if(view===0){
    text($('#octave'),'C'+oct);
    text($('#head'),'Slot '+slot+' · '+((s[3]&(1<<slot-1))?'Active':'Unloaded')+' · Generation '+s[19]);
    for(let i=0;i<16;i++){
      const b=$('#slots').children[i];
      const name=(i>=14&&(s[13]&(1<<(i-14))))?(i===14?'Wood':'Dusk'):sounds[s[256+i]];
      text(b,(i+1)+' '+name);hit(b,slot===i+1);b.classList.toggle('loaded',!!(s[3]&(1<<i)));
      if(slot===i+1)text($('#readout'),name+' · '+(s[6]?'Step '+(s[7]+1):'Live'))
    }
  }
  if(view===1){
    if(last!==lamps){
      const f=Uint8Array.from(atob(lamps),c=>c.charCodeAt(0));
      for(let i=0;i<220;i+=4)apc.receive(apc.ports.feedback,[f[i+1],f[i+2],f[i+3]]);
      apc.setKeyLights(f.subarray(220));last=lamps
    }
    $('#page').value=s[10];
    text($('#position'),'Step '+(s[7]+1)+' · Beat '+(s[9]+1)+' · Slot '+s[12]);
    all('#steps button').forEach((b,i)=>{hit(b,i===s[7]);b.classList.toggle('window',i>=s[8]&&i<s[8]+4)})
  }
  if(view===2)piano(s);
  if(view===3){
    text($('#score'),'APC track '+(s[11]+1)+' · '+s[36]+' events');
    text($('#record'),s[30]>=0?'End take':'Record MIDI');
    text($('#tape'),(s[16]?'Recording':s[18]?'Overdub armed':s[15]?'Looping':s[14]?'Stopped':'Empty')+' · '+(s[17]/48000).toFixed(2)+' s · take '+s[14]);
    hit($('#streams'),s[13]===3)
  }
  if(view===4){
    text($('#usb'),usb);$('#background').checked=background;hit($('#thru'),s[43]);
    const input=+$('#direction').value===21,n=+$('#channel').value;
    const mask=n?s[(input?223:303)+n]:s[input?42:44];
    let list=[];for(let i=0;i<16;i++)if(mask&(1<<i))list.push(i+1);
    text($('#mapping'),'Applied → '+(list.join(', ')||'none')+' · last slot '+s[32]+' · '+s[31]+' events')
  }
}
/*deps/legacy.js*/
paint();setInterval(paint,90);
