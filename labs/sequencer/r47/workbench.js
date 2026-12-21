// Standalone client. Only the C++ owner decides when armed input starts a take.
const $ = s=>document.querySelector(s), $$ = s=>[...document.querySelectorAll(s)];
const reference = /*REPLAY*/{}, sounds = /*SAMPLES*/{}, studioLog = /*STUDIO*/'', report = /*REPORT*/'';
const rate = reference.hz, step = reference.quarterTicks/4, length = 128*step;
const names = ['PC','APC keys','Aux'], chords = [[50,53,57],[50,53,58],[53,57,60],[52,55,60]];
const colours = ['#ff967a','#bab0ff','#8be8c0','#f9d776'];
const storageKey = 'miniMIDI.performance.NIGHT8.settings.v1';
let engine, state, time, origin, firstAttack, finished=false, pulses=0, ctx, clip, canUndo=false;
const keys = new Map(), voices = [], buffers = new Map();
const call = line=>JSON.parse(engine.ccall('run','string',['string'],[line]));
const onset = row=>(row[0]&240)===144 && row[2]>0;
function tell(text,alert=false) {
  $('#info').textContent=text;
  $('#info').toggleAttribute('data-alert',alert);
}
function download(name,data,type='application/json') {
  const link=document.createElement('a');
  link.href=URL.createObjectURL(new Blob([data],{type}));
  link.download=name;
  link.click();
  setTimeout(()=>URL.revokeObjectURL(link.href),30000);
}
function quiet() {
  for(const v of voices) v.node.stop();
  voices.length=0;
}
function preview(events) {
  if(!ctx || $('#sound').getAttribute('aria-pressed')!=='true') return;
  for(const [frame,track,status,key,velocity,src,port] of events) {
    const id=[track,status&15,key,src,port].join('-');
    const t=ctx.currentTime+(frame-events[0][0])/rate;
    if((status&240)===128 || ((status&240)===144&&!velocity)){
      const v=voices.find(x=>x.id===id&&!x.released);
      if(v){
        v.released=true;
        v.gain.gain.setTargetAtTime(0,t,.026);
        v.node.stop(t+.14);
      }
    } else if((status&240)===144){
      const name=track===2?key:track===1?'halo':'reed';
      if(!sounds[name]) continue;
      if(!buffers.has(name)){
        const pcm=new Int16Array(Uint8Array.from(atob(sounds[name]),c=>c.charCodeAt(0)).buffer);
        const b=ctx.createBuffer(1,pcm.length,22050);
        b.getChannelData(0).set(Float32Array.from(pcm,x=>x/32768));
        buffers.set(name,b);
      }
      const node=ctx.createBufferSource(), gain=ctx.createGain();
      node.buffer=buffers.get(name);
      if(track!==2) node.playbackRate.value=2**((key-(track===1?72:60))/12);
      gain.gain.value=.28*velocity/127;
      node.connect(gain).connect(ctx.destination);
      const v={node,gain,id};
      node.onended=()=>{const i=voices.indexOf(v);if(i>=0) voices.splice(i,1);};
      voices.push(v);
      node.start(t);
    }
  }
}
$('#sound').onclick=async()=>{
  try{
    if(!ctx) ctx=new AudioContext();
    const on=$('#sound').getAttribute('aria-pressed')!=='true';
    if(on) await ctx.resume(); else quiet();
    $('#sound').setAttribute('aria-pressed',on);
    $('#sound').textContent=on?'Sound on':'Sound off';
  }catch{tell('Sound unavailable. You can still play the score visually.',true);}
};
for(let i=1;i<=8;i++) $('#bars').insertAdjacentHTML('beforeend','<b>'+i+'</b>');
for(const [i,name] of names.entries()){
  $('#routes').insertAdjacentHTML('beforeend',`<span>${name}</span>`+['monitor','record'].map(k=>
    `<label><input type="checkbox" data-field="${k}" value="${1<<i}" aria-label="${k==='record'?'Record':'Hear'} ${name}"></label>`).join(''));
}
function draw(){
  if(!state) return;
  const canvas=$('#grid'), w=canvas.clientWidth, h=canvas.clientHeight, ratio=devicePixelRatio||1;
  canvas.width=w*ratio;canvas.height=h*ratio;
  const c=canvas.getContext('2d');
  c.scale(ratio,ratio);
  for(let i=0;i<32;i++){
    c.fillStyle=i%4?'#ffffff09':'#ffffff21';
    c.fillRect(Math.floor(w*i/32),0,1,h);
  }
  for(let j=1;j<=3;j++){c.fillStyle='#292d35';c.fillRect(0,j*39, w,1);}
  function hit(tr,x,n,v,duration){
    const lower=[50,67,36,45][tr],span=[11,12,16,24][tr];
    const y=tr*39+28-Math.min(1,Math.max(0,(n-lower)/span))*22;
    c.fillStyle=colours[tr];
    c.globalAlpha=tr===1 && state.halo===1?.18:.55+v/280;
    c.beginPath();
    c.roundRect(w*x,y,Math.max(2,w*duration-1),5,1.5);
    c.fill();
  }
  for(const [i,row] of reference.score.entries()){
    const [frame,tr,status,n,v]=row;
    if(!onset([status,n,v])) continue;
    const end=reference.score.find((r,j)=>j>i && r[1]===tr && r[3]===n && (r[2]&240)===128);
    hit(tr,frame/reference.endExclusive,n,v,((end?.[0]??frame+5760)-frame)/reference.endExclusive);
  }
  for(const [i,row] of state.rows.entries()){
    const [tick,status,n,v,source]=row;
    if(!onset([status,n,v])) continue;
    const end=state.rows.find((r,j)=>j>i&&r[2]===n&&r[4]===source&&!onset(r.slice(1))&&[128,144].includes(r[1]&240));
    hit(3,tick/length,n,v,((end?.[0]??tick+step)-tick)/length);
  }
  c.globalAlpha=1;
}
const pad=x=>String(x).padStart(2,'0');
function clock(){
  const n=finished?128:Math.floor(state.tick/step);
  $('#counter').textContent=pad(1+Math.floor(n/16))+'.'+(1+Math.floor(n/4)%4)+'.'+pad(1+n%4);
  $('#bpm').textContent=(state.bpm/1000).toFixed(state.bpm%1000?1:0)+' BPM';
  $('#cursor').style.left='min(calc(100% - 2px), '+(finished?100:state.tick%length/length*100)+'%)';
  $$('#bars b').forEach((el,i)=>el.classList.toggle('here',Math.floor(n/16)===i));
  $('#readback').textContent=['Internal','Following','Freewheel'][state.clock]+' · '+pulses+' pulses out · revision '+state.revision;
}
function reflect(){
  const s=state.settings, busy=state.armed>=0||state.recording>=0, waiting=state.armed>=0;
  $('#manual').setAttribute('aria-pressed',s.recordStart==='play');
  $('#first').setAttribute('aria-pressed',s.recordStart==='firstNote');
  $('#record').setAttribute('aria-pressed',busy);
  $('#record span').textContent=waiting?'Cancel':busy?'End take':'Record';
  $('#panic').textContent=state.panic?'Resume input':'Panic';
  $('#play').disabled=!!state.running||!!state.panic;
  $('#record').disabled=!!state.panic||!s.record;
  $('#run').textContent=state.panic?'Panic':waiting?'Armed · 4':busy?'Recording':state.running?'Playing':finished?'Complete':'Stopped';
  $('#scene').textContent=state.pending===1?'Queued':state.halo===1?'Halo out':'Queue break';
  $('#scene').disabled=!state.running||state.halo===1||state.pending===1;
  $('#finish').disabled=!state.running;
  for(const el of $$('#routes input')){
    el.checked=!!(s[el.dataset.field]&Number(el.value));
    el.disabled=busy;
  }
  for (const el of $$('#manual,#first,#follow,#send,#remote,#load')) el.disabled=busy;
  for (const k of ['remote','follow']) $('#'+k).selectedIndex=s[k]+1;
  $('#send').selectedIndex=s.send?1+Math.log2(s.send):0;
  $('#routing').textContent='Take 4 listens to '+(names.filter((_,i)=>s.record&(1<<i)).join(' + ')||'no inputs');
  const attacks=state.rows.filter(r=>onset(r.slice(1)));
  $('#proof').textContent=attacks.length?`${attacks.length} attacks · first at ${(firstAttack/48).toFixed(1)} ms`:'Waiting for a take';
  $('#hint').hidden=!!attacks.length;
  $('#hint').textContent=waiting?(s.recordStart==='play'?'Waiting for Play':'Waiting for the first note'):busy?'Recording…':'Arm Record to fill this lane';
  draw();clock();
}
function request(cmd, audible=true){
  const old=state;
  state=call(cmd);
  if(!state.running && (cmd==='stop'||cmd==='reset'||cmd==='panic')) quiet();
  if(!old?.running && state.running) {finished=false;time=performance.now();origin=state.frame;}
  if(cmd.startsWith('boot')) firstAttack=undefined;
  if(firstAttack===undefined && state.rows.some(r=>onset(r.slice(1)))) firstAttack=state.frame-origin;
  if(audible) preview(state.midi);
  pulses+=state.pulses.length;
  if(!cmd.startsWith('advance') || old.recording!==state.recording || old.pending!==state.pending) reflect();
  else clock();
  return state;
}
function finish(){
  if(!state.running) return;
  quiet();
  let guard=0;
  // Service up to the exact eighth boundary. Do not monitor a catch-up burst.
  while(state.window===1 && guard++<60) {
    const left=Math.max(1,Math.ceil((length-state.tick)*1000/state.bpm));
    request('advance '+Math.min(left,120000),false);
  }
  finished=true;
  request('stop',false);
  tell(state.window===0?'Eight bars complete. Press Keep 8 to copy the recording input.':'Window incomplete. Try a fresh run.',state.window!==0);
}
function renderToNow(){
  if(!state?.running) return;
  const now=performance.now();
  const elapsed=Math.floor((now-time)*48);
  if(elapsed<=0) return;
  const frames=Math.min(elapsed,Math.max(1,Math.ceil((length-state.tick)*1000/state.bpm)));
  time+=frames/48;
  request('advance '+frames,elapsed<4800);
  if(state.tick>=length) finish();
}
function refresh(){renderToNow();requestAnimationFrame(refresh);}
function instruction(){
  const wait=state.settings.recordStart==='play';
  if(state.panic) return tell('Panic latched. Resume input, then press Play.');
  if(state.armed>=0) return tell(wait?'Track 4 armed. Press Play, then leave your rest.':'Track 4 armed. Play a routed chord, or press Play for a rest.');
  if(state.recording>=0) return tell('Recording track 4. Tap a chord or press A, S, D or F.');
  if(state.running) return tell('Playing NIGHT 8. Record starts a take immediately.');
  tell(wait?'Press Record, then Play. Wait a beat and hold Dm.':'Press Record, then hold Dm to start on beat one.');
}
function configure(patch) {
  const s={...state.settings,...patch};
  request(['settings',Number(s.recordStart==='firstNote'),s.follow,s.remote,s.send,s.monitor,s.record].join(' '));
  if(state.result!==0) return tell('Setting rejected. Check clock loops and the armed track.',true);
  instruction();
}
function playChord(i){
  if(keys.has(i) || state.panic) return;
  renderToNow();
  const source=$('#source').selectedIndex;
  keys.set(i,source);
  $$('.pads button')[i].classList.add('on');
  for (const n of chords[i]) request('midi '+source+' 144 '+n+' 90');
  instruction();
  if(!(state.settings.record & (1<<source))) tell(names[source]+' is outside the recording route.');
}
function release(i){
  if(!keys.has(i)) return;
  renderToNow();
  for(const n of chords[i]) request('midi '+keys.get(i)+' 128 '+n+' 0');
  keys.delete(i);
  $$('.pads button')[i].classList.remove('on');
}
function releaseAll(){for(const i of [...keys.keys()]) release(i);}
$$('.pads button').forEach((b,i)=>{
  b.onpointerdown=e=>{b.setPointerCapture(e.pointerId);playChord(i);};
  b.onlostpointercapture=()=>release(i);
  b.onkeydown=e=>{if(e.key===' '||e.key==='Enter'){e.preventDefault();playChord(i);}};
  b.onkeyup=e=>{if(e.key===' '||e.key==='Enter') release(i);};
  b.onblur=()=>release(i);
});
window.addEventListener('keydown',e=>{
  if(e.ctrlKey||e.altKey||e.metaKey||e.repeat||e.target.tagName==='SELECT')return;
  const i='asdf'.indexOf(e.key.toLowerCase());
  if(i>=0) playChord(i);
});
window.addEventListener('keyup',e=>release('asdf'.indexOf(e.key.toLowerCase())));
window.addEventListener('blur',releaseAll);
window.addEventListener('resize',draw);
window.addEventListener('pagehide',quiet);
for (const el of $$('#routes input')) el.onchange=()=>configure({[el.dataset.field]:state.settings[el.dataset.field]^Number(el.value)});
$('#manual').onclick=()=>configure({recordStart:'play'});
$('#first').onclick=()=>configure({recordStart:'firstNote'});
for(const k of ['follow','remote']) $('#'+k).onchange=e=>configure({[k]:e.target.selectedIndex-1});
$('#send').onchange=e=>configure({send:[0,1,2,4][e.target.selectedIndex]});
for(const cmd of ['play','record','stop','one']) $('#'+cmd).onclick=()=>{
  renderToNow(); finished=false;
  request(cmd);
  if(state.result) tell('Command unavailable. Check the current transport state.',true);
  else instruction();
};
$('#panic').onclick=()=>{
  const panic=!state.panic;
  request(panic?'panic':'resume');
  if(panic)releaseAll();
  instruction();
};
$('#finish').onclick=finish;
$('#scene').onclick=()=>{renderToNow();request('scene 1');tell('Halo drops out on the next downbeat.');};
$('#reset').onclick=()=>{
  releaseAll();quiet();finished=false;pulses=0;clip=null;
  $('#clip').hidden=true;
  request('boot 0');instruction();
};
$('#ticks').onclick=()=>{
  const source=$('#source').selectedIndex;
  for(let k=0;k<24;k++){request('midi '+source+' 248 0 0',false);request('advance 1200',false);}
  time=performance.now();
  tell(state.clock===1?'Clock acquired. Without more pulses, the song will freewheel.':'Pulses ignored. Set Follow to match Play from.');
};
for(const [k,status] of [['remotePlay',250],['remoteStop',252],['continue',251]])
  $('#'+k).onclick=()=>{
    renderToNow();
    request('midi '+$('#source').selectedIndex+' '+status+' 0 0');
    if(state.result) tell('Ignored. Select the same source under Remote and Play from.',true);
    else instruction();
  };
$('#save').onclick=()=>{
  try{localStorage.setItem(storageKey,JSON.stringify(state.settings));tell('NIGHT 8 settings saved in this browser.');}
  catch{tell('Browser storage is unavailable.',true);}
};
$('#load').onclick=()=>{
  try{
    const s=JSON.parse(localStorage.getItem(storageKey));
    if(!s)return tell('No saved NIGHT 8 settings in this browser.');
    configure(s);
    if(!state.result)tell('NIGHT 8 settings recalled.');
  }catch{tell('Could not recall settings.',true);}
};
function displayClip(id){
  const {take,opening,length,barFrames,startFrame}=state;
  clip={hz:rate,startFrame,barFrames,length,opening,take};
  $('#clip').hidden=false;
  $('#summary').textContent=take.length+' events · '+(length/rate).toFixed(2)+' s';
  $('#opening').textContent=take.length?'Offsets in frames at 48 kHz. Move an event in the spare copy.':'The recording input was silent. Try playing a chord during the song.';
  $('#event').replaceChildren(...take.map(r=>new Option('#'+r[0]+' · '+r[1]+' · '+names[r[7]]+' · '+(r[6]?'On ':'Off ')+r[5],r[0])));
  if(id) $('#event').value=id;
  $('#earlier').disabled=$('#later').disabled=!take.length;
  $('#undo').disabled=!canUndo;
}
$('#keep').onclick=()=>{
  renderToNow();request('keep');
  if(state.result!==0) return tell(state.window===1?'Keep 8 needs eight complete bars.':'Missing history. The last good take is safe.',true);
  canUndo=false;displayClip();
  tell('Eight bars copied. The original song is unchanged.');
};
function move(delta){
  const id=$('#event').value,row=clip.take.find(r=>r[0]===Number(id));
  request('move '+id+' '+Math.max(0,Math.min(clip.length-1,row[1]+delta)));
  if(!state.result){canUndo=true;displayClip(id);}
}
$('#earlier').onclick=()=>move(-480);
$('#later').onclick=()=>move(480);
$('#undo').onclick=()=>{const id=$('#event').value;request('revert');canUndo=false;displayClip(id);};
$('#export').onclick=()=>download('NIGHT-8-take.json',JSON.stringify(clip,null,2));
$('#replay').onclick=()=>download('replay.json',JSON.stringify(reference)+'\n');
$('#studio').onclick=()=>download('settings.jsonl',studioLog,'text/plain');
$('#report').onclick=()=>download('R47.md',report,'text/plain');
createNight().then(vm=>{
  engine=vm;
  request('boot 0');
  instruction();
  document.body.dataset.ready='true';
  refresh();
});
