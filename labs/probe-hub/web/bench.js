"use strict";
const $=s=>document.querySelector(s), all=s=>[...document.querySelectorAll(s)];
const targets=[
  ['A','Main controller','PC USB · microSD · I²C controller · TDM D0','00','26 / 27','28 / 29','#146c60','#e2f4ed','#c1ddd3'],
  ['B','Display & LEDs','OLED · RGB strip · black hub device · TDM D1','10','3 / 2','0 / 1','#305da8','#e6effc','#c9d9f3'],
  ['C','USB host','Powered hub · APC Key 25 · USB audio · TDM D2','01','6 / 7','4 / 5','#944d18','#f9eddf','#ead7bd']
];
const facts=[
  ['Verified','Three independent targets','All three YD-RP2040 boards reported the expected flash UID over UART and SWD. Their heartbeats advanced independently. Select Details on a board for pins and strap values.'],
  ['Installed','Silent workbench','The same firmware on A, B and C exposes the identity and packet tests. B runs the visual controls. C hosts the powered hub. The TDM, A’s two USB paths, storage and audio tests below used separate firmware.'],
  ['Passed','54,000 packets','Each UART ran at 300 packets/s for 60 s. No losses, CRC failures or overflows. All 16 concurrent SWD reads of B matched. The slowest control query took 14.94 ms.'],
  ['Recovered','B through BOOTSEL','B restarted by UART, entered the USB loader and returned by SWD. A and C kept answering. B’s probe error counter increased by two during this exercise.'],
  ['Observed','B’s OLED and strip','The OLED acknowledged 0x3C. The camera showed B42 and the border. All 66 steps across 22 pixels and three colours showed a colour change in two fresh frames. Glare obscures some adjacent positions. Positions 22 and 23 gave no visible change.'],
  ['Watch','One failed SWD read','B’s first 3 MHz firmware comparison stopped at 0x100048f0. Twenty subsequent reads at 1 and 3 MHz matched. Cause unresolved.'],
  ['Passed','I²C across three boards','A read both full UIDs 100 times each at 50 and 100 kHz using the installed GPIO pull-ups. During B’s restart, A missed 17 reads and recovered in 65.6 ms. C answered all 300 reads.'],
  ['Passed','Six TDM paths at 48 kHz','A drives the clock and frame sync. Each YD sends on one lane and reads two. Delaying the PIO sampler by two cycles fixed corrupt return data at 12.288 MHz. The pattern includes PCM, notes, controller bursts and a CRC.'],
  ['Measured','2 ms event returns','B and C returned A’s frame stamp and MIDI event on time in four loaded 96-frame trials. At 8 frames, A rejected 582 stale returns from B and 14,525 from C.'],
  ['Recovered','Display and bus stalls','A full OLED redraw blocked B for 107 ms. Reading both neighbours ten times blocked A for 35 ms. Draining the queues between small writes and reads kept both gaps under 2 ms and eliminated frame loss in the repeats.'],
  ['Recovered','Clock stop and restart','Listeners release their lines on clock loss. A full host rearm took 54 ms after stopping A, or 466 ms with a deliberate 400 ms wait after restarting B. Discard invalid frames while a peer is away.'],
  ['Passed','Digital replay in RAM','A captured 2,048 frames from C. The replay matched 64 note-ons, 64 releases and 384 controller events. No notes remained active. B displayed BEAT with a moving green pixel.'],
  ['Watch','Locked microSD on A','The 7.97 GB card reported locked. LBA 0 could not be read, even after an authorized erase attempt. Contents are uncertain. Storage latency needs another card.'],
  ['Observed','B’s I²S microphone','Five seconds at 48 kHz, with the OLED meter on and off. Each run saw 239,999 left samples, a silent right slot, no clipping and no losses. The meter raised the peak queue from 2 to 342 samples. Audio was discarded.'],
  ['Passed','PC ↔ A ↔ black hub ↔ B','A echoed 1,500 PC MIDI events and answered over CDC. It also hosted B on PIO USB. A USB hub descriptor fix unlocked the VIA hub. All 1,000 MIDI packets matched after reconnecting B. These are separate echo tests.'],
  ['Watch','Intermittent A–B timeouts','Three later tests timed out after 31, 367 and 935 correct echoes. One failure happened with TDM off. Three consecutive loaded repeats passed. The root cause is open.'],
  ['Observed','C’s native USB host','Two Realtek hub controllers lead to the APC, miniMIDI Studio on a second Zero and a TX USB Audio card. The APC pads use MIDI cable 1. The visual fixture opens only the pad output. We also observed a shared USB buffer fault during hub startup.'],
  ['Observed','APC pad lights','All 40 pad commands were acknowledged and changed the visible colour. The camera distinguished 30 individual positions. Glare and timing made 10 ambiguous. Pad 0 is at lower right and 39 at upper left. No key or knob input test yet.'],
  ['Passed','Silent USB duplex','On the unplugged audio adapter only, C sent 192 bytes of digital silence and discarded 96 input bytes per millisecond. A five-second simultaneous run completed all 5,000 transfers each way. No analog quality test.'],
  ['Recovered','USB discovery on C','The APC appeared in four of six early warm starts. C now retries discovery twice on the affected port. All 30 warm starts on the installed image showed all five entries at the first check, about 3.65 s after reboot. Two starts used recovery. The light test can use B alone if the APC stays unavailable.'],
  ['Watch','Debugging A’s USB experiment','OpenOCD crashed on exit with A’s experimental USB device active. Disconnecting that device in firmware restored SWD operations. The installed workbench leaves A’s USB device off.'],
  ['Excluded','Speaker outputs','Sound previews run only in the browser. The amplifier paths on A and C stay idle. A’s microphone shares its clocks with the amplifier.']
];
function pcb(color){
  const edge=[...Array(20)].map((_,i)=>'<circle cx="'+(23+i*8)+'" cy="0" r="2.5" stroke="#deb56a" stroke-width="1.75" fill="#132628"/>').join('');
  return '<svg class="pcb" viewBox="0 0 188 85" aria-hidden="true"><rect x="17" y="2" width="170" height="81" rx="6" fill="#16292f"/><g stroke="#45626a" fill="none" stroke-width="1.7"><path d="M37 14H83V33M43 69H99V58M50 46H110L147 13M107 53L131 69H161M148 42H180M140 47V21H121"/></g><g transform="translate(0 9)">'+edge+'</g><g transform="translate(0 76)">'+edge+'</g><rect x="1" y="26" width="37" height="32" rx="3" fill="#bdcacc"/><path stroke="#819499" stroke-width="3" d="M6 28V55M32 28V55"/><rect x="48" y="21" width="17" height="15" rx="2" fill="#eef2ef"/><rect x="52" y="25" width="9" height="7" fill="#48575e"/><rect x="51" y="46" width="22" height="17" fill="#0b181f"/><rect x="86" y="24" width="37" height="37" rx="2" fill="#091a20" stroke="#b3c1bf" stroke-dasharray="2 2" stroke-width="3"/><text x="104.5" y="45" font-size="7" fill="#c6d1cf" text-anchor="middle">RP2040</text><rect x="140" y="35" width="13" height="16" fill="#aeb4b1"/><rect x="160" y="33" width="18" height="18" rx="3" fill="white"/><circle cx="169" cy="42" r="6.5" fill="'+color+'"/><path d="M159 21H176M159 63H176" stroke="#aaadae" stroke-width="7"/></svg>';
}
targets.forEach(([role,title,devices,straps,swd,uart,color,paper,grid],idx)=>{
  const n=idx+1;
  $('#boards').insertAdjacentHTML('beforeend','<article style="--accent:'+color+';--paper:'+paper+';--grid:'+grid+'"><div class="device"><span class="slot">'+role+'</span><div><div class="eyebrow">SLOT 0'+n+'</div><h2>'+title+'</h2></div>'+pcb(color)+'</div><div class="content"><div class="response"><span class="dot"></span><span>Previously verified</span><small>YD-RP2040</small></div><p>'+devices+'</p><details><summary>Details &amp; pins</summary><dl><dt>GP27 / GP26</dt><dd>'+straps+'</dd><dt>Zero CLK / IO</dt><dd>'+swd+'</dd><dt>Zero TX / RX</dt><dd>'+uart+'</dd><dt>Target TX / RX</dt><dd>0 / 1</dd><dt>Received / sent</dt><dd class="bytes">—</dd><dt>Errors / overflows</dt><dd class="errors">—</dd><dt>Last attempt</dt><dd class="when">—</dd></dl></details><div class="choices"><button data-op="identify'+n+'" aria-label="Identify '+role+'">Identify</button><button data-op="echo'+n+'" aria-label="Test '+role+' with 10 packets">10 packets</button></div></div></article>');
});
for(const [state,title,desc] of facts){
  const row=document.createElement('div');
  row.innerHTML='<span class="'+(['Planned','Pending','Watch'].includes(state)?'pending':'')+'">'+state+'</span><strong>'+title+'</strong><p>'+desc+'</p>';
  $('#entries').append(row);
}
function route(){
  const results=location.hash==='#results', timing=location.hash==='#r38';
  const fromTiming=!$('#releaseView').hidden;
  $('#r111').hidden=timing;
  $('#r204').hidden=timing||results;
  $('#r210').hidden=timing||results;
  $('#r271').hidden=timing||results;
  $('#r218').hidden=timing||results;
  $('#r222').hidden=timing||results;
  $('#r259').hidden=timing||results;
  $('#r231').hidden=timing||results;
  $('#r284').hidden=timing||results;
  $('#r113').hidden=timing;
  $('#r95').hidden=timing;
  $('#benchView').hidden=results||timing;
  $('#resultsView').hidden=!results;
  $('#releaseView').hidden=!timing;
  $('.intro').hidden=$('#pair').hidden=timing;
  for (const a of all('nav a')) a.removeAttribute('aria-current');
  $('nav a[href="'+(timing?'#r38':results?'#results':'#bench')+'"]').setAttribute('aria-current','page');
  if(location.hash==='#r131') $('#r95').scrollIntoView();
  else if(location.hash==='#r113') $('#r113').scrollIntoView();
  else if(location.hash==='#r111') $('#r111').scrollIntoView();
  else if(location.hash==='#r204') $('#r204').scrollIntoView();
  else if(location.hash==='#r271') $('#r271').scrollIntoView();
  else if(location.hash==='#r218') $('#r218').scrollIntoView();
  else if(location.hash==='#r222') $('#r222').scrollIntoView();
  else if(location.hash==='#r259') $('#r259').scrollIntoView();
  else if(location.hash==='#r231') $('#r231').scrollIntoView();
  else if(location.hash==='#r284') $('#r284').scrollIntoView();
  else window.scrollTo(0,0);
  if(fromTiming&&!timing)refresh();
}
window.addEventListener('hashchange',route);route();
$('#printR111').onclick=()=>{
  document.body.classList.add('print-field');
  window.addEventListener('afterprint',()=>document.body.classList.remove('print-field'),{once:true});
  window.print();
};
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
// These are local interpretations of display and test data. Previewing a
// phrase never sends anything. Passive inventory refreshes stay quiet.
const {degree,note}=ProbeSound;
const lightSteps=['tagMIDI','ledR00','padR00','ledG10','padG18','ledB21','padB39','clear','padOff'];
const boardKey=[50,54,57];
let bufferNotes=()=>[], bitNotes=()=>[], padNumber='00';
function visualNotes(op,at=0) {
  if (op.startsWith('tag')) {
    return [...op.slice(3)].map((c,i)=>note(degree(parseInt(c,36)%12),at+i*.12,.3));
  }
  if (/^(led|pad)[RGB]\d\d$/.test(op)) {
    const n=Number(op.slice(4)), root={R:0,G:2,B:4}[op[3]];
    const key=op.startsWith('pad')?degree(n%8)+Math.floor(n/8)*5:degree(n%11);
    return [note(key+root,at,.43), note(key-12,at+.03,.34,.5)];
  }
  if (op==='grid'||op==='frame') {
    const shape=op==='grid'?[0,2,0,2]:[0,2,4,0];
    return shape.map((v,i)=>note(degree(v),at+i*.13,.26));
  }
  return [];
}
const pixelOp=()=>'led'+color+$('#pixel').value.padStart(2,'0');
function sceneNotes() {
  if(!$('#releaseView').hidden)return bitNotes();
  if(!$('#resultsView').hidden)return bufferNotes();
  if(!$('#panelC').hidden)return visualNotes('pad'+shade+padNumber);
  const oled=$('#letters');
  return [...visualNotes(oled.className==='border'?'frame':oled.className==='grid'?'grid':'tag'+oled.textContent),
    ...visualNotes(pixelOp(),.53)];
}
const sound=ProbeSound.mount(document,sceneNotes);
all('#boards details').forEach((details,i)=>{
  details.ontoggle=()=>{
    if(details.open)sound.play(()=>targets[i][6].split(' / ').map((pin,k)=>
      note(boardKey[i]+(+pin%12),.17*k,.44)));
  };
});
function replyNotes(rows) {
  return rows.flatMap((r,i)=>{
    if(r.error)return [];
    if(r.output)return visualNotes(r.output);
    const key=boardKey[r.slot-1], t=.16*i;
    if(r.samples)return r.samples.map((ms,j)=>note(key+(j%3)*5,j*.09,.14,.4+Math.min(ms,10)/20));
    if(r.devices)return ['hubs','studio','audio','apc'].flatMap((d,j)=>
      r.devices[d]?[note(key+[0,5,7,12][j],t+j*.11,.26)]:[]);
    return [note(key,t,.34)];
  });
}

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
  sound.play();
};
for (const btn of all('[data-shade]'))btn.onclick=()=>{
  shade=btn.dataset.shade;
  for(const b of all('[data-shade]'))b.setAttribute('aria-pressed',String(b===btn));
  sound.play();
};
for(let row=7;row>=0;row--)for(let col=4;col>=0;col--){
  const n=String(8*col+row).padStart(2,'0'), pad=document.createElement('button');
  pad.textContent=n;pad.id='pad'+n;
  pad.setAttribute('aria-label','Light APC pad '+n);
  pad.onclick=()=>{
    padNumber=n;
    send('pad'+shade+n);
  };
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
  if(row.output?.startsWith('tag')){
    $('#letters').textContent=row.output.slice(3);$('#letters').className='';
  }
  if(row.output?.startsWith('led')){
    $('#pixel').value=+row.output.slice(4);
    setColor(row.output[3]);
  }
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
  if(msg.error){endTour();return;}
  if(msg.action==='check'){
    const b=msg.rows.find(row=>row.slot===2);
    if(!b || b.error){endTour();log('Light test needs B');return;}
    const apc=msg.rows.find(row=>row.slot===3)?.devices?.apc;
    tour=lightSteps.filter(op=>apc||!op.startsWith('pad'));
    if(!apc)log('APC unavailable · testing B’s OLED and strip only');
  }else if(msg.rows.some(row=>row.error)){
    endTour();log('Light test interrupted · outputs time out automatically');return;
  }
  if(!tour.length){
    endTour();log(msg.action==='clear'?'Light test complete · B only · outputs cleared':'Light test complete · outputs cleared');return;
  }
  const hold=msg.action.startsWith('pad') || (msg.action.startsWith('led') && !tour[0].startsWith('pad'));
  tourTimer=setTimeout(()=>send(tour.shift()),hold?1800:520);
}
$('#tour').onclick=()=>{
  if(!paired && sound.enabled){
    // Compress the same tour into one phrase. No timers, pairing or sends.
    sound.play(()=>lightSteps.flatMap((op,i)=>visualNotes(op,i===0?0:.6+(i-1)*.21)));
    log('Light test · Browser preview only',false);
    return;
  }
  if(!paired)return pair();
  if(tour){
    endTour();log('Light test stopped · outputs time out automatically');return;
  }
  if(busy)return;
  tour=[];
  $('#tour').textContent='Stop light test';
  send('check');
};
function setMode(){
  document.body.classList.toggle('paired',paired);
  $('#pair').lastChild.textContent=paired?' Disconnect':' Pair controls';
  $('#mode').textContent=paired?'Operator paired · 115200 baud':mode;
  for(const el of all('[data-op], #light, #sendtag button, #pads button'))el.disabled=busy||!!tour;
  $('#tour').disabled=busy&&!tour;
}
async function refresh(){
  if(!$("#releaseView").hidden)return;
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
  if(!document.hidden && !$('#benchView').hidden && camAllowed){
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
    if(!$('#benchView').hidden)sound.play(()=>replyNotes(msg.rows));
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
  if(!paired && sound.enabled){
    if(op==='clear'||op==='padOff'){
      if(op==='clear'){$('#letters').textContent='';$('#letters').className='';}
      else $('#selection').textContent='Choose a pad';
      sound.stop();
      return;
    }
    const notes=visualNotes(op);
    if(notes.length){
      if(op.startsWith('pad'))$('#selection').textContent='Pad '+op.slice(4)+' · Browser preview only';
      sound.play(()=>notes);
      return;
    }
  }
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
function setColor(c){
  color=c;
  for(const b of all('[data-color]'))b.setAttribute('aria-pressed',String(b.dataset.color===color));
  preview();
}
const playPixel=()=>sound.play(()=>visualNotes(pixelOp()));
for(const el of all('[data-color]'))el.onclick=()=>{setColor(el.dataset.color);playPixel();};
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
  pixel.onclick=()=>{$('#pixel').value=n;preview();playPixel()};
  $('#strip').append(pixel);
}
$('#pixel').oninput=()=>{preview();playPixel();};preview();
$('#light').onclick=()=>send(pixelOp());
function tag(){
  $('#tag').value=$('#tag').value.toUpperCase().replace(/[^0-9A-Z]/g,'').slice(0,4);
  $('#letters').className='';$('#letters').textContent=$('#tag').value;
}
$('#tag').oninput=()=>{tag();sound.play(()=>visualNotes('tag'+$('#tag').value));};$('#sendtag').onsubmit=e=>{e.preventDefault();tag();send('tag'+$('#tag').value)};
$('#wipe').onclick=()=>$('#log').replaceChildren();
log('Pair controls to send requests to the bench.',false);
refresh().then(camera);
setInterval(refresh,5000);

async function study(){
  const response=await fetch('./soak.json',{cache:'no-store'});
  if(!response.ok)return;
  const data=await response.json(), boards=Object.entries(data.receivers);
  const duration=Math.min(...boards.map(([,r])=>r.seconds));
  const minimum=Math.min(...boards.flatMap(([,r])=>Object.values(r.paths)));
  $('#trial').textContent=Math.floor(duration/60)+' min at 48 kHz · At least '+minimum.toLocaleString()+' frames per path across all six directions. No detected sequence errors, corrupt frames or overruns.';
  $('#mixedData').textContent='During the run · '+data.pcEvents.toLocaleString()+' PC MIDI events · '+data.loopPackets.toLocaleString()+' MIDI packets via B · '+data.isoPacketsEach.toLocaleString()+' silent USB audio packets each way in bursts.';
  for(const [role,r] of boards){
    const box=document.createElement('div');
    box.style.setProperty('--accent',targets.find(t=>t[0]===role)[7]);
    box.innerHTML='<div class="heading"><b></b><strong></strong></div><div class="track"><span></span></div><small></small>';
    box.querySelector('b').textContent=role+' · Peak';
    box.querySelector('strong').textContent=r.queueFrames+' frames';
    box.querySelector('small').textContent=(r.maxPauseUs/1000).toFixed(3)+' ms longest service gap';
    $('#peaks').append(box);
  }
  function change(){
    const n=+$('#depth').value, overflow=[];
    $('#depthValue').textContent=n+' frames · '+(n/48).toFixed(2)+' ms';
    all('#peaks .track').forEach((el,i)=>{
      const [role,r]=boards[i];
      if(r.queueFrames>=n)overflow.push(role);
      el.classList.toggle('full',r.queueFrames>=n);
      el.firstChild.style.width=Math.min(100,r.queueFrames*100/n)+'%';
    });
    $('#margin').className=overflow.length?'bad':'ok';
    $('#margin').textContent=overflow.length?'Would fill on '+overflow.join(', '):'Above all observed peaks';
  }
  bufferNotes=()=>boards.map(([role,r],i)=>{
    const depth=+$('#depth').value, full=r.queueFrames>=depth;
    const key=boardKey['ABC'.indexOf(role)];
    return note(key-(full?12:0),i*.25,full ? .1 : .24+.32*(1-r.queueFrames/depth));
  });
  $('#depth').oninput=()=>{change();sound.play();};
  change();
  $('#study').hidden=false;
}
study().catch(()=>{$('#study').hidden=true});

// Replay only the frozen records embedded by r38/page.py. No operator channel.
async function releaseViewer() {
  const view = $('#releaseView');
  if (view.hidden || view.dataset.loaded) return;
  view.dataset.loaded = 'true';
  const file = JSON.parse($('#r38-data').textContent);
  const bytes = x => Uint8Array.from(atob(x), c => c.charCodeAt(0));
  $('#r38Download').href = URL.createObjectURL(new Blob([bytes(file.bundle)], {type:'application/zip'}));
  const stream = new Blob([bytes(file.trace)]).stream().pipeThrough(new DecompressionStream('gzip'));
  const data = await new Response(stream).json();
  const boards = ['A','B','C'], range = $('#r38Position'), wave = $('#r38Wave');
  const frame = $('#r38Frame'), channel = $('#r38Channel'), edges = $('#r38Edges');
  const runs = {
    missed: ['Missed sync',data.modes.missed.opposedExample.index,'B skipped the first frame sync. Its queue never emptied, so the starvation guard never caught the one-frame offset.'],
    guard: ['Guarded',6784,'Each pulse ends independently. An empty queue disables B until the next explicit arm. All assigned bits matched in this run.'],
    base: ['Original',258,'All three outputs stay enabled. Sending a zero still drives the wire. This configuration requires three separate wires.'],
    pulse: ['Timed pulses',336,'The output switches off after five system clock ticks. This sender can resume out of phase if data arrives late.'],
    starve: ['Empty queue',800,'B ran out of DMA data at bit 32 of frame 2. It released and stayed off for the rest of the capture.'],
    late: ['Late refill',data.modes.late.opposedExample.index,'After a delay of one channel B continued with old masks. Some of its pulses landed in another sender’s slot.'],
    lockout: ['Refill blocked',data.modes.late.opposedExample.index,'The same delayed refill left B parked. Its remaining assigned bits were lost, but no other sender shared an enabled bit.'],
    halt: ['Halted CPU',6784,'B’s core was halted before clocks started. PIO and DMA still consumed the finite schedule and released the pin.']
  };
  let mode, q;
  for (const [id,[label,start]] of Object.entries(runs)) {
    const button = document.createElement('button');
    button.textContent = label;
    button.dataset.run = id;
    button.onclick = () => select(id, start);
    $('#r38Cases').append(button);
  }
  data.frames.forEach((n,i) => {if (i) frame.add(new Option(n,i));});
  for (let i=0;i<16;i++) channel.add(new Option(i,i));
  const boundaries = new Map();
  edges.add(new Option('Jump to a guarded handoff…',''));
  for (const line of data.edges.trim().split('\n').slice(1)) {
    const [epoch,kind,n,bit,a,b,index,status,,,gap,bin] = line.split(',');
    const timing = status==='switch' ? gap+' ns' : status;
    edges.add(new Option(`Map ${epoch} · ${n} / ${bit} · ${a} → ${b} · ${timing}`,index));
    boundaries.set(+index,{a,b,status,gap,bin});
  }
  const owner = i => data.owners[Math.floor(i/16)];
  const pattern = (lane,i) => data.words[data.modes[mode].pins[lane].charCodeAt(i)-65];
  function draw() {
    const width = wave.clientWidth;
    if (!width) return;
    const label = width<420 ? 47 : 67, colCount = Math.max(4,Math.min(12,Math.floor((width-label)/62)));
    const step = (width-label-3)/colCount;
    // Never draw a continuous transition across two disjoint capture windows.
    const k = q>>8, n = data.frames[k];
    const lo = (k-(k>1 && data.frames[k-1]===n-1 ? 1:0))*256;
    const hi = (k+(data.frames[k+1]===n+1 ? 2:1))*256;
    const start = Math.min(hi-colCount,Math.max(lo,q-Math.floor(colCount/2)));
    wave.setAttribute('viewBox',`0 0 ${width} 228`);
    let svg = `<rect x="${label+(q-start)*step}" width="${step}" height="228" rx="4" fill="#275963"/>`;
    function text(x,y,value,color='#c4dadb',anchor='middle') {
      svg+=`<text x="${x}" y="${y}" text-anchor="${anchor}" font-size="12" fill="${color}">${value}</text>`;
    }
    text(0,15,'BIT',undefined,'start');
    text(0,222,'OWNER',undefined,'start');
    for (let j=0;j<colCount;j++) {
      const i=start+j, x=label+j*step, color=i===q?'white':'#b8d5d9';
      svg+=`<path d="M${x} 23v178" stroke="${i%256?'#39565c':'#d4e4e6'}"/>`;
      text(x+step/2,15,i%256,color);
      text(x+step/2,222,owner(i),color);
    }
    boards.forEach((b,lane)=>{
      const y=68+60*lane, color=['#6ae7c3','#8fc7ff','#ffc782'][lane];
      text(0,y-9,b+' GP'+(4+lane),color,'start');
      svg+=`<path d="M${label} ${y}H${width}" stroke="#39565c"/>`;
      let path='M'+label+' ', dots='';
      for (let j=0;j<colCount;j++) {
        const bits=pattern(lane,start+j), size=step/bits.length;
        for (let r=0;r<bits.length;r++) {
          const top=y-29*Number(bits[r]), end=label+j*step+(r+1)*size;
          path+=(j||r?'V':'')+top+'H'+end;
          dots+=`<circle cx="${end-size/2}" cy="${top}" r="2" fill="${color}"/>`;
        }
      }
      svg+=`<path d="${path}" fill="none" stroke="${color}" stroke-width="1.8"/>`+dots;
    });
    wave.innerHTML=svg;
  }
  bitNotes=()=>{
    // Slow down the captured bits. Keep the replay inside a contiguous run.
    const score=[], run=data.modes[mode], k=q>>8;
    const lo=(k-(k>1 && data.frames[k-1]===data.frames[k]-1?1:0))*256;
    const hi=(k+(data.frames[k+1]===data.frames[k]+1?2:1))*256;
    const start=Math.min(hi-8,Math.max(lo,q-3));
    for(let i=start;i<start+8;i++){
      const t=(i-start)*.128;
      score.push(note(38,t,.094,i===q ? .9 : .4));
      boards.forEach((_,lane)=>{
        if (!pattern(lane,i).includes('1'))return;
        const bit=Number(run.rx[0][i])>>(2-lane)&1;
        score.push(note(boardKey[lane]+12*bit,t,.18,i===q ? .95 : .56));
      });
    }
    return score;
  };
  function select(id,i,listen=true) {
    mode=id;
    q=Math.max(+range.min,Math.min(+range.max,i));
    const k=q>>8, run=data.modes[id], edge=id==='guard' && boundaries.get(q);
    range.value=q;
    frame.value=k;
    channel.value=(q%256)>>4;
    edges.value=edge?q:'';
    $('#r38Back').disabled=q===+range.min;
    $('#r38Forward').disabled=q===+range.max;
    for (const b of all('#r38Cases button')) b.setAttribute('aria-pressed',String(b.dataset.run===id));
    $('#r38Index').textContent=`Frame ${data.frames[k]} · Bit ${q%256} · Channel ${channel.value}`;
    const driven=boards.filter((_,lane)=>pattern(lane,q).includes('1'));
    const readings=run.rx.map(rx=>driven.map(b=>Number(rx[q])>>(2-boards.indexOf(b))&1).join(''));
    const agree=new Set(readings).size===1;
    const conflict=agree && new Set(readings[0]).size>1;
    const mark=$('#r38Mark');
    mark.parentElement.classList.toggle('r38-alert',driven.length>1 || (driven.join('')||'-')!==owner(q));
    mark.textContent=driven.length ? driven.join(' + ')+' enabled'+(conflict?' · Opposite values':'') : 'All three outputs off';
    const evidence = agree ? 'All receivers saw '+driven.map((b,j)=>b+' = '+readings[0][j]).join(', ')+'.' :
      'Receivers A / B / C saw '+readings.join(' / ')+' in enabled pin order.';
    $('#r38Now').textContent=(owner(q)==='-'?'Unassigned. ':'Assigned to '+owner(q)+'. ')+
      (driven.length ? evidence : 'A released line can retain its previous level.');
    $('#r38Mode').textContent=`${run.multi} shared bits · ${run.opposed} opposed · ${run.missing} missing`;
    $('#r38Explain').textContent=runs[id][2];
    $('#r38Resolution').textContent=edge && edge.status==='switch'
      ? `${edge.a} → ${edge.b} · Apparent gap ${edge.gap} ns. Moving one sample on each side changes it by ${edge.bin} ns. Clock skew and pad delay remain unbounded.`
      : 'Each bit spans 81.38 ns. Samples are scaled to the local bit on each board. These digital traces cannot prove a positive electrical gap.';
    const hit=run.opposedExample;
    if (id!=='base' && hit && q===hit.index) {
      $('#r38Resolution').textContent=`Apparent overlap ${-hit.estimate_ns} ns. One sample per board changes it by ${hit.bin_ns} ns. The traces have independent time bases.`;
    }
    draw();
    if(listen)sound.play();
  }
  range.oninput=()=>select(mode,+range.value);
  frame.onchange=()=>select(mode,+frame.value*256+q%256);
  channel.onchange=()=>select(mode,(q>>8)*256+16*Number(channel.value));
  edges.onchange=()=>{if(edges.value)select('guard',+edges.value);};
  $('#r38Back').onclick=()=>select(mode,q-1);
  $('#r38Forward').onclick=()=>select(mode,q+1);
  $('#r38Worst').onclick=()=>select('guard',6784);
  $('#r38Wrap').onclick=()=>select('guard',1280);
  select('missed',runs.missed[1],false);
  new ResizeObserver(draw).observe(wave);
}
function showRelease() {
  releaseViewer().catch(()=>{
    $('#r38Index').textContent='Trace unavailable. Download the evidence below.';
  });
}
window.addEventListener('hashchange',showRelease);
showRelease();
