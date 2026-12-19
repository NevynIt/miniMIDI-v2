"use strict";
const $=s=>document.querySelector(s), all=s=>[...document.querySelectorAll(s)];
const targets=[
  ['A','Main controller','PC USB · microSD · I²C controller · TDM D0','5044187888936B1C','00','26 / 27','28 / 29','#146c60','#e2f4ed','#c1ddd3'],
  ['B','Display & LEDs','OLED · RGB strip · black hub device · TDM D1','50447350C057631C','10','3 / 2','0 / 1','#305da8','#e6effc','#c9d9f3'],
  ['C','USB host','Powered hub · APC Key 25 · USB audio · TDM D2','5044187858B16B0C','01','6 / 7','4 / 5','#944d18','#f9eddf','#ead7bd']
];
const facts=[
  ['Verified','Three independent targets','All three YD-RP2040 boards reported the expected flash UID over UART and SWD. Their heartbeats advanced independently. Select Details on a board for pins and strap values.'],
  ['Passed','54,000 packets','Each UART ran at 300 packets/s for 60 s. No losses, CRC failures or overflows. All 16 concurrent SWD reads of B matched. The slowest control query took 14.94 ms.'],
  ['Recovered','B through BOOTSEL','B restarted by UART, entered the USB loader and returned by SWD. A and C kept answering. B’s probe error counter increased by two during this exercise.'],
  ['Observed','B’s OLED and strip','The OLED acknowledged 0x3C. The camera showed B42 and the border. A dim red pixel was visible between positions 0 and 21. Positions 22 and 23 gave no visible change.'],
  ['Watch','One failed SWD read','B’s first 3 MHz firmware comparison stopped at 0x100048f0. Twenty subsequent reads at 1 and 3 MHz matched. Cause unresolved.'],
  ['Passed','I²C across three boards','A read both full UIDs 100 times each at 50 and 100 kHz using the installed GPIO pull-ups. During B’s restart, A missed 17 reads and recovered in 65.6 ms. C answered all 300 reads.'],
  ['Passed','Six TDM paths at 48 kHz','A drives the clock and frame sync. Each YD sends on one lane and reads two. Delaying the PIO sampler by two cycles fixed corrupt return data at 12.288 MHz. The pattern includes PCM, notes, controller bursts and a CRC.'],
  ['Recovered','Clock stop and restart','Listeners release their lines on clock loss. A full host rearm took 54 ms after stopping A, or 466 ms with a deliberate 400 ms wait after restarting B. Discard invalid frames while a peer is away.'],
  ['Passed','Digital replay in RAM','A captured 2,048 frames from C. The replay matched 64 note-ons, 64 releases and 384 controller events. No notes remained active. B displayed BEAT with a moving green pixel.'],
  ['Watch','Locked microSD on A','The 7.97 GB card reported locked. LBA 0 could not be read, even after an authorized erase attempt. Contents are uncertain. Storage latency needs another card.'],
  ['Observed','B’s I²S microphone','Five seconds at 48 kHz, with the OLED meter on and off. Each run saw 239,999 left samples, a silent right slot, no clipping and no losses. The meter raised the peak queue from 2 to 342 samples. Audio was discarded.'],
  ['Passed','PC ↔ A ↔ black hub ↔ B','A echoed 1,500 PC MIDI events and answered over CDC. It also hosted B on PIO USB. A USB hub descriptor fix unlocked the VIA hub. All 1,000 MIDI packets matched after reconnecting B. These are separate echo tests.'],
  ['Observed','C’s native USB host','Two Realtek hub controllers lead to the APC, miniMIDI Studio on a second Zero and a TX USB Audio card. The APC pads use MIDI cable 1. Automatic MIDI input caused a host fault, so the visual fixture opens only the pad output.'],
  ['Passed','Silent USB duplex','On the unplugged audio adapter only, C sent 192 bytes of digital silence and discarded 96 input bytes per millisecond. A five-second simultaneous run completed all 5,000 transfers each way. No analog quality test.'],
  ['Watch','Warm startup and debugging','The APC sometimes failed to reappear on a warm host boot. OpenOCD also crashed on exit with A’s experimental USB device active. Disconnecting that device in firmware restored SWD operations.'],
  ['Excluded','Speaker outputs','The interface has no audio controls. The local amplifier paths on A and C stay idle. A’s microphone shares its clocks with the amplifier.']
];
function pcb(color){
  const edge=[...Array(20)].map((_,i)=>'<circle cx="'+(23+i*8)+'" cy="0" r="2.5" stroke="#deb56a" stroke-width="1.75" fill="#132628"/>').join('');
  return '<svg class="pcb" viewBox="0 0 188 85" aria-hidden="true"><rect x="17" y="2" width="170" height="81" rx="6" fill="#16292f"/><g stroke="#45626a" fill="none" stroke-width="1.7"><path d="M37 14H83V33M43 69H99V58M50 46H110L147 13M107 53L131 69H161M148 42H180M140 47V21H121"/></g><g transform="translate(0 9)">'+edge+'</g><g transform="translate(0 76)">'+edge+'</g><rect x="1" y="26" width="37" height="32" rx="3" fill="#bdcacc"/><path stroke="#819499" stroke-width="3" d="M6 28V55M32 28V55"/><rect x="48" y="21" width="17" height="15" rx="2" fill="#eef2ef"/><rect x="52" y="25" width="9" height="7" fill="#48575e"/><rect x="51" y="46" width="22" height="17" fill="#0b181f"/><rect x="86" y="24" width="37" height="37" rx="2" fill="#091a20" stroke="#b3c1bf" stroke-dasharray="2 2" stroke-width="3"/><text x="104.5" y="45" font-size="7" fill="#c6d1cf" text-anchor="middle">RP2040</text><rect x="140" y="35" width="13" height="16" fill="#aeb4b1"/><rect x="160" y="33" width="18" height="18" rx="3" fill="white"/><circle cx="169" cy="42" r="6.5" fill="'+color+'"/><path d="M159 21H176M159 63H176" stroke="#aaadae" stroke-width="7"/></svg>';
}
targets.forEach(([role,title,devices,uid,straps,swd,uart,color,paper,grid],idx)=>{
  const n=idx+1;
  $('#boards').insertAdjacentHTML('beforeend','<article style="--accent:'+color+';--paper:'+paper+';--grid:'+grid+'"><div class="device"><span class="slot">'+role+'</span><div><div class="eyebrow">SLOT 0'+n+'</div><h2>'+title+'</h2></div>'+pcb(color)+'</div><div class="content"><div class="response"><span class="dot"></span><span>Previously verified</span><small>YD-RP2040</small></div><p>'+devices+'</p><details><summary>Details &amp; pins</summary><dl><dt>Flash UID</dt><dd>'+uid+'</dd><dt>GP27 / GP26</dt><dd>'+straps+'</dd><dt>Zero CLK / IO</dt><dd>'+swd+'</dd><dt>Zero TX / RX</dt><dd>'+uart+'</dd><dt>Target TX / RX</dt><dd>0 / 1</dd><dt>Received / sent</dt><dd class="bytes">—</dd><dt>Errors / overflows</dt><dd class="errors">—</dd><dt>Last attempt</dt><dd class="when">—</dd></dl></details><div class="choices"><button data-op="identify'+n+'" aria-label="Identify '+role+'">Identify</button><button data-op="echo'+n+'" aria-label="Test '+role+' with 10 packets">10 packets</button></div></div></article>');
});
for(const [state,title,desc] of facts){
  const row=document.createElement('div');
  row.innerHTML='<span class="'+(['Planned','Pending','Watch'].includes(state)?'pending':'')+'">'+state+'</span><strong>'+title+'</strong><p>'+desc+'</p>';
  $('#entries').append(row);
}
function route(){
  const results=location.hash==='#results';
  $('#bench').hidden=results; $('#results').hidden=!results;
  for (const a of all('nav a')) a.removeAttribute('aria-current');
  $('#'+(results?'results':'bench')).hidden=false;
  all('nav a')[results?1:0].setAttribute('aria-current','page');
}
window.addEventListener('hashchange',route);route();
let ws,paired=false,busy=false,active=false,color='G',toastId,clockDelta=0,mode='Read-only',camAllowed=false;
function log(message,notify=true){
  const entry=document.createElement('p'), t=document.createElement('time');
  t.textContent=new Date().toLocaleTimeString('en-GB');
  entry.append(t,document.createTextNode(message));
  $('#log').prepend(entry);$('#log').scrollTop=0;
  if($('#log').childElementCount>40) $('#log').lastChild.remove();
  if (notify){
    clearTimeout(toastId);$('#toast').textContent=message;$('#toast').hidden=false;
    toastId=setTimeout(()=>$('#toast').hidden=true,3600);
  }
}
const shades={R:'#ff7167',G:'#5cffaf',B:'#5ab4ff'};
let shade='G', padTimer, portStamp=0;
function inventory(devices){
  if(devices && devices.at<portStamp)return;
  portStamp=devices?.at||0;
  const age=Math.max(0,Math.floor((Date.now()+clockDelta-portStamp)/1000));
  const recent=!!devices&&age<60;
  $('#portTime').textContent=devices?'Last checked '+new Date(portStamp).toLocaleString():'Use Check USB for a live inventory.';
  for(const id of ['hubs','studio','audio','apc']){
    const el=$('#'+id), count=devices?.[id];
    el.textContent=!devices?'—':!count?'Missing':id==='hubs'?count+' found':id==='apc'?'LED ready':'Found';
    el.className=!recent?'':count?'ok':'bad';
  }
  $('#padStatus').textContent=!recent?'Check USB for status':devices.apc?'USB output ready':'APC unavailable';
  $('#padStatus').className=!recent?'':devices.apc?'ok':'bad';
}
function padReply(op){
  clearTimeout(padTimer);
  const clear=()=>{
    for(const el of all('#pads button'))el.classList.remove('lit');
    $('#selection').textContent='One pad · Clears after 15 s';
  };
  clear();
  if(op==='padOff')return log('C · Pad clear acknowledged');
  const btn=$('#pad'+op.slice(4));
  btn.classList.add('lit');btn.style.setProperty('--color',shades[op[3]]);
  $('#selection').textContent='Pad '+op.slice(4)+' · Auto-clear in 15 s';
  padTimer=setTimeout(clear,15000);
  log('C · '+op+' sent to APC · clears in 15 s');
}
for (const tab of all('.tabs button'))tab.onclick=()=>{
  for (const other of all('.tabs button')){
    other.setAttribute('aria-pressed',String(other===tab));
    $('#'+other.getAttribute('aria-controls')).hidden=other!==tab;
  }
};
for (const btn of all('[data-shade]'))btn.onclick=()=>{
  shade=btn.dataset.shade;
  for(const b of all('[data-shade]'))b.setAttribute('aria-pressed',String(b===btn));
};
for(let row=7;row>=0;row--)for(let col=4;col>=0;col--){
  const n=String(8*col+row).padStart(2,'0'), pad=document.createElement('button');
  pad.textContent=n;pad.id='pad'+n;
  pad.setAttribute('aria-label','Light APC pad '+n);
  pad.onclick=()=>send('pad'+shade+n);
  $('#pads').append(pad);
}
function update(row,notify=false){
  const el=all('article')[row.slot-1];
  if(!el || +el.dataset.time>row.at) return;
  el.dataset.time=row.at;
  const r=el.querySelector('.response'), title=r.children[1], ms=r.children[2];
  const age=Math.max(0,Math.floor((Date.now()+clockDelta-row.at)/1000));
  r.className='response '+(row.error?'bad':'ok');
  title.textContent=row.error?'Check failed':age<60?'Verified '+age+'s ago':age<3600?'Verified '+Math.floor(age/60)+'m ago':'Last verified';
  ms.textContent=row.error?'—':row.ms.toFixed(2)+' ms';
  el.querySelector('.when').textContent=new Date(row.at).toLocaleTimeString('en-GB');
  el.querySelector('.bytes').textContent=row.error?'—':row.rx.toLocaleString()+' / '+row.tx.toLocaleString();
  el.querySelector('.errors').textContent=row.error?'—':row.errors+' / '+row.overflow;
  if(!notify) return;
  if(row.devices)inventory({...row.devices,at:row.at});
  if(row.slot===3 && row.error)inventory(null);
  if(row.error) return log(targets[row.slot-1][0]+' · '+row.error);
  if(row.samples) return log(row.role+' · 10/10 CRC matches · '+(row.samples.reduce((a,b)=>a+b,0)/10).toFixed(2)+' ms average');
  if(row.output?.startsWith('pad'))return padReply(row.output);
  if(row.devices)return log('C · '+row.devices.hubs+' hubs · '+(row.devices.studio+row.devices.audio+row.devices.apc)+' devices found');
  if(row.output==='clear'){
    $('#letters').textContent='';$('#letters').className='';
  }
  if(row.output) return log('B · '+(row.output==='clear'?'Clear acknowledged':row.output+' acknowledged · clears in 20 s'));
  log(row.role+' · UID matched · '+ms.textContent,false);
}
// Only preapproved visual operations. Wait for a receipt before scheduling
// another step, including the two clear commands. The boards also time out.
let tour=null,tourTimer;
function endTour(){
  clearTimeout(tourTimer);
  tour=null;
  $('#tour').textContent='Run light test';
  setMode();
}
function advanceTour(msg){
  if(!tour)return;
  if(msg.error || msg.rows.some(row=>row.error)){
    endTour();return;
  }
  if(!tour.length){
    endTour();log('Light test complete · outputs cleared');return;
  }
  tourTimer=setTimeout(()=>send(tour.shift()),msg.action.startsWith('pad')?1800:520);
}
$('#tour').onclick=()=>{
  if(!paired)return pair();
  if(tour){
    endTour();log('Light test stopped · outputs time out automatically');return;
  }
  if(busy)return;
  tour=['ledR00','padR00','ledG10','padG18','ledB21','padB39','clear','padOff'];
  $('#tour').textContent='Stop light test';
  send('tagMIDI');
};
function setMode(){
  document.body.classList.toggle('paired',paired);
  $('#pair').lastChild.textContent=paired?' Disconnect':' Pair controls';
  $('#mode').textContent=paired?'Operator paired · 115200 baud':mode;
  for(const el of all('[data-op], #light, #sendtag button, #pads button'))el.disabled=busy||!!tour;
  $('#tour').disabled=busy&&!tour;
}
async function refresh(){
  try{
    const response=await fetch('./observations.json',{cache:'no-store',signal:AbortSignal.timeout(3500)});
    if(!response.ok)throw Error();
    const data=await response.json();
    clockDelta=data.now-Date.now();
    active=true;
    $('#probe').textContent='RP2040-Zero · '+(data.probe?'USB connected':'USB unavailable')+' · '+(data.camera?'Camera updating':'Camera stale');
    if(data.probe){
      for(const row of data.rows)update(row);
    }else{
      for(const r of all('.response')){r.className='response';r.children[1].textContent='Disconnected';r.children[2].textContent='—'}
    }
    inventory(data.ports);
    mode='View only · Pair to send a request';
    camAllowed=!!data.camera;
  }catch{
    active=false;camAllowed=false;inventory(null);
    $('#probe').textContent='Reference view · Live service unavailable';
    mode='Reference view';
    for (const r of all('.response')){r.className='response';r.children[1].textContent='No live data';r.children[2].textContent='—'}
  }
  setMode();
  if(!camAllowed) hideFrame();
}
function hideFrame(){
  $('#image').hidden=true;$('#noFeed').hidden=false;
}
const isLabs=location.protocol==='https:' && location.pathname.startsWith('/minimidi/probe-hub/');
if(!isLabs) $('#viewer').href='https://ai.dweomyr.it/minimidi/webcam/';
async function camera(){
  if(!isLabs)return;
  if(!document.hidden && !$('#bench').hidden && camAllowed){
    const pic=$('#image');
    try{
      const response=await fetch('../webcam/latest.jpg?t='+Date.now(),{cache:'no-store',signal:AbortSignal.timeout(3500)});
      if(!response.ok || !response.headers.get('Content-Type')?.startsWith('image/jpeg')) throw Error();
      const last=Date.parse(response.headers.get('Last-Modified'));
      if(last && Math.abs(Date.now()+clockDelta-last)>5500)throw Error();
      const old=pic.src;pic.src=URL.createObjectURL(await response.blob());
      await pic.decode();
      if(old) URL.revokeObjectURL(old);
      pic.hidden=false;$('#noFeed').hidden=true;
    } catch {hideFrame();$('#camstate').textContent='Preview unavailable'}
  }
  setTimeout(camera,$('#image').hidden?4000:550);
}
function pair(){
  if(paired){ws.close();return}
  $('#error').textContent=active?'':'Live service unavailable on this page.';
  $('#dialog').showModal();$('#key').focus();
}
$('#pair').onclick=pair;
$('#cancel').onclick=()=>$('#dialog').close();
$('#dialog').onclose=()=>{ $('#key').value=''; if(!paired && ws)ws.close() };
$('#pairForm').onsubmit=e=>{
  e.preventDefault();
  $('#error').textContent='Connecting…';
  const url=new URL('./experiments',location.href);url.protocol=location.protocol==='https:'?'wss:':'ws:';
  if(ws)ws.close();
  const socket=new WebSocket(url);ws=socket;
  const key=$('#key').value.trim();$('#key').value='';
  socket.onopen=()=>socket.send(key);
  socket.onmessage=event=>{
    if(ws!==socket)return;
    const msg=JSON.parse(event.data);
    busy=false;
    if(msg.paired){
      paired=true;$('#dialog').close();setMode();
      log('Paired · checking identities',false);send('check');return;
    }
    setMode();
    advanceTour(msg);
    if(msg.error)return log(msg.error);
    msg.rows.forEach(row=>update(row,true));
    if(msg.action==='check')log(msg.rows.filter(row=>!row.error).length+' of 3 boards verified');
  };
  socket.onclose=()=>{
    if(ws!==socket)return;
    if(paired)log('Controls disconnected');
    else $('#error').textContent='Unable to pair. Check the key and live service.';
    paired=false;busy=false;endTour();
  };
};
function send(op){
  if(!paired)return pair();
  if(ws.readyState!==WebSocket.OPEN){endTour();return}
  if(busy)return;
  busy=true;setMode();ws.send(op);
}
for (const el of all('[data-op]')) el.onclick=()=>{
  const op=el.dataset.op;
  if(op==='grid'||op==='frame'){
    $('#letters').textContent='';$('#letters').className=op==='frame'?'border':op;
  }
  send(op);
};
for(const el of all('[data-color]')) el.onclick=()=>{
  color=el.dataset.color;
  for(const b of all('[data-color]'))b.setAttribute('aria-pressed',String(b===el));
  preview();
};
function preview(){
  const n=+$('#pixel').value;
  $('#number').textContent='№ '+String(n).padStart(2,'0');
  all('#strip button').forEach((el,i)=>{
    el.classList.toggle('active',n===i);
    el.style.setProperty('--color',shades[color]);
  });
}
for(let n=0;n<22;n++){
  const pixel=document.createElement('button');
  pixel.title='Select pixel '+n;pixel.setAttribute('aria-label',pixel.title);
  pixel.onclick=()=>{$('#pixel').value=n;preview()};
  $('#strip').append(pixel);
}
$('#pixel').oninput=preview;preview();
$('#light').onclick=()=>send('led'+color+$('#pixel').value.padStart(2,'0'));
function tag(){
  $('#tag').value=$('#tag').value.toUpperCase().replace(/[^0-9A-Z]/g,'').slice(0,4);
  $('#letters').className='';$('#letters').textContent=$('#tag').value;
}
$('#tag').oninput=tag;$('#sendtag').onsubmit=e=>{e.preventDefault();tag();send('tag'+$('#tag').value)};
$('#wipe').onclick=()=>$('#log').replaceChildren();
log('Pair controls to run a silent test.',false);
refresh().then(camera);
setInterval(refresh,5000);
