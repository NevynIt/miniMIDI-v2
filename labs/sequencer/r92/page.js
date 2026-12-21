// All connections, history, editing and timed deliveries run in the C++ owner.
// The optional monitor only reads the recovered take and its deliveries.
'use strict';
const $=q=>document.querySelector(q);
const sources=['Keys','Pads','Dial'],colors=['#82efcc','#beabff','#ff997d'];
const logos=[
  '<path fill-rule="evenodd" d="M1 4h22v16H1zm2 2v12h4v-5H6V6zm6 7v5h5v-5h-1V6h-3v7zm7 0v5h5V6h-4v7z"/>',
  [2,13].flatMap(x=>[2,13].map(y=>'<rect x="'+x+'" y="'+y+'" width="9" height="9" rx="2"/>')).join(''),
  '<circle cx="12" cy="12" r="9" fill="none" stroke="currentColor" stroke-width="2.4"/><path stroke="currentColor" stroke-width="2.5" d="M12 12l5-6"/>'
];
const masks={relay:[15,252,0],keys:[255,0,0],pads:[0,255,0],both:[255,255,0],none:[0,0,0],
  unplug:[15,252,0],over:[15,252,0]};
const fmt=x=>x.toLocaleString('en-US');
const key=n=>['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'][n%12]+(Math.floor(n/12)-1);
const pitch=([,,,,status,a,b])=>(status&240)===192?'PC '+a:(status&240)===176?'CC '+a:
  ((status&240)===144&&b?'On ':'Off ')+key(a);
let call,mask,capture,take,saved,played,selected,disconnect=false,stress=false,pending=false,edited=false;
let animation,startTime,frame=0;
function download(file,data,type){
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([data],{type}));a.download=file;a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),20000);
}
// 125 BPM = 480000 µs per quarter. At 23040 PPQ a tick is one 48 kHz frame.
// Preserve even zero-length gaps and use a MIDI Port meta-event for each change.
function midiFile(t){
  const bytes=[], be=(n,k)=>Array.from({length:k},(_,i)=>(n>>>(8*(k-1-i)))&255);
  const delta=n=>{
    let v=[n&127];
    while((n>>>=7))v.unshift((n&127)|128);
    return v;
  };
  bytes.push(0,255,81,3,...be(480000,3));
  let last=0,port=-1;
  for(const [,f,,s,status,a,b] of t.rows){
    bytes.push(...delta(f-last));
    if(s!==port){bytes.push(255,33,1,s,0);port=s}
    bytes.push(status,a);
    if(![192,208].includes(status&240))bytes.push(b);
    last=f;
  }
  bytes.push(...delta(t.length-last),255,47,0);
  return new Uint8Array([77,84,104,100,0,0,0,6,0,0,0,1,...be(23040,2),
    77,84,114,107,...be(bytes.length,4),...bytes]);
}
function buildMatrix(){
  const m=$('#patch');
  m.innerHTML=['Source',1,2,3,4,5,6,7,8,'Sent','Written'].map((l,i)=>
    '<span class="head '+(i===9?'sent':'')+'">'+l+'</span>').join('');
  for(let i=0;i<3;i++){
    const name=sources[i];
    m.insertAdjacentHTML('beforeend',`<button data-all="${i}" style="--tone:${colors[i]}" class="input"
     aria-label="Toggle all ${name} bars"><svg viewBox="0 0 24 24" aria-hidden="true">${logos[i]}</svg>${name}</button>`);
    for(let b=0;b<8;b++){
      const label=name+' to Memory · bar '+(b+1);
      const el=document.createElement('button');
      el.className='pad';el.style.setProperty('--tone',colors[i]);
      el.setAttribute('aria-label',label);el.title=label;
      el.dataset.source=i;el.dataset.bar=b;
      el.onclick=()=>{mask[i]^=1<<b;patchChanged()};
      m.append(el);
    }
    m.insertAdjacentHTML('beforeend',`<span class="stat sent" id="sent${i}"></span><span class="stat written" style="--tone:${colors[i]}" id="to${i}"></span>`);
    $('[data-all="'+i+'"]').onclick=()=>{mask[i]=mask[i]===255?0:255;patchChanged()};
  }
}
function patchChanged(){
  $('#scene').value='custom';
  rerun();
}
function example(){
  const s=$('#scene').value;
  mask=[...masks[s]];disconnect=s==='unplug';stress=s==='over';$('#enabled').checked=true;
  rerun();
}
function rerun(){
  pause();resetConfirm();
  const on=$('#enabled').checked;
  capture=call(['run',...mask,48,+on,+disconnect,+stress,0].join(' '));
  pending=true;
  $('#power').textContent=on?'On':'Off';
  document.querySelectorAll('.input,.pad').forEach(el=>{
    el.disabled=!on;
    if(el.classList.contains('input'))return;
    const i=+el.dataset.source, b=+el.dataset.bar;
    el.setAttribute('aria-pressed',on&&!!(mask[i]&(1<<b)));
    el.classList.toggle('absent',on&&disconnect&&i===1&&b===5);
  });
  sources.forEach((s,i)=>{
    $('#sent'+i).textContent=capture.monitor[i];
    $('#to'+i).dataset.sent=capture.monitor[i];
    $('#to'+i).textContent=capture.accepted[i];
  });
  const ready=capture.status==='ready';
  $('#writes').textContent=!on?'Memory is off':ready?
    fmt(capture.written)+' written · '+capture.wanted+' in the last eight bars':
    fmt(capture.lost)+' of '+fmt(capture.wanted)+' required events lost';
  $('#retention').textContent=!on?'The other destination still receives MIDI. Your last take stays here.':
    !ready?'The 128 slots filled up. Your last take is safe.':
    disconnect?'Pads offline in bar 6 · '+capture.stale+' missed. No messages added on reconnect.':
    stress?'Extra CCs sent on Keys · '+capture.overwritten+' evictions.':
    capture.written?fmt(capture.overwritten)+' old events replaced · '+capture.capacity+' slots. '+(pending&&take?'Keep 8 replaces the take below.':''):
    'No events reached Memory. The other destination still receives all three sources.';
  $('.summary').classList.toggle('bad',!ready);
  $('#keep').disabled=!ready;
  updateTag();
}
function updateTag(){
  $('#tag').textContent=pending?'Previous take':edited?'Edited':'';
}
function keep(){
  if(edited&&$('#keep').dataset.confirm!=='yes'){
    $('#keep').dataset.confirm='yes';$('#keep').textContent='Replace?';
    $('#message').textContent='This will replace your edits with a fresh copy. Tap Replace to confirm.';
    return;
  }
  resetConfirm();
  take=call('keep');saved=take;
  pending=false;edited=false;
  $('#undo').disabled=true;
  show(5,'Select a note or choose an event. The rolling history stays unchanged.');
  if(!disconnect&&!stress&&capture.written)
    $('#retention').textContent=fmt(capture.overwritten)+' old events replaced · '+capture.capacity+' slots. Your take is separate.';
}
function resetConfirm(){
  $('#keep').dataset.confirm='no';$('#keep').innerHTML='Keep 8 <span>↓</span>';
}
function setFrame(f){
  frame=f;
  if(!take)return;
  $('#line').style.left=100*f/take.length+'%';
  $('#timer').textContent=(f/take.rate).toFixed(2)+' / '+(take.length/take.rate).toFixed(2)+' s';
}
function listen() {
  LabPreview.play({
    frames:take.length, position:()=>Math.max(0,(performance.now()-startTime)*48),
    render(ctx,bus) {
      const monitor=scoreMonitor(ctx,bus);
      const send=(at,src,st,a,b)=>monitor.send(at,src===1?2:0,st,a,b,src,0);
      const {held,sustained,pedals,programPlusOne}=take.opening;
      for (let ch=0;ch<16;ch++) for (let src=0;src<sources.length;src++) {
        if (programPlusOne[ch]) send(0,src,192+ch,programPlusOne[ch]-1,0);
        if (pedals[src] & (1<<ch)) send(0,src,176+ch,64,127);
      }
      for (const [,src,st,a,b] of sustained) {
        send(0,src,st,a,b);
        send(0,src,128+(st&15),a,0);
      }
      for (const [,src,st,a,b] of held) send(0,src,st,a,b);
      for (const [at,,src,st,a,b] of played.delivered) send(at,src,st,a,b);
    }
  });
}
LabSound.onMonitor(on=>{ if(on && animation) listen(); });
function pause(){
  LabPreview.stop();
  cancelAnimationFrame(animation);animation=0;document.body.classList.remove('running');
  $('#play').innerHTML='<span>▶</span> '+(frame&&take&&frame<take.length?'Resume':'Replay');
}
function animate(now){
  const f=Math.max(0,Math.min(take.length,Math.floor((now-startTime)*48)));
  setFrame(f);
  const hit=played.delivered.findLast(r=>r[0]<=f);
  if(hit){
    const [at,id,s,st,a,b]=hit;
    $('#message').textContent=fmt(at)+' frames · #'+id+' · '+sources[s]+' '+pitch([id,at,0,s,st,a,b])+' · '+b;
  }
  if(frame>=take.length){
    pause();$('#message').textContent=played.delivered.length+' MIDI events replayed to the digital receiver.';
  }else animation=requestAnimationFrame(animate);
}
function play(){
  if(animation){pause();return}
  played=call('play 48');
  if(frame>=take.length)setFrame(0);
  startTime=performance.now()-frame/48;
  if (LabSound.listening) listen();
  $('#play').innerHTML='<span>Ⅱ</span> Pause';
  document.body.classList.add('running');
  animation=requestAnimationFrame(animate);
}
function describe(state){
  const labels=k=>sources[k[1]]+' '+key(k[3]);
  const list=[...state.held.map(labels),...state.sustained.map(k=>labels(k)+' sustained')];
  if(state.pedals.some(Boolean))list.push('pedal down');
  return list.join(' · ')||'Clear';
}
function show(id,note){
  setFrame(0);pause();resetConfirm();updateTag();
  played=call('play 48');
  $('#count').textContent=take.rows.length+' events · 125 BPM';
  $('#states').innerHTML='<span><b>At cut</b> &nbsp;'+describe(take.opening)+'</span><span><b>At end</b> &nbsp;'+describe(played.end)+'</span>';
  const list=$('#pick');list.replaceChildren();
  for(const r of take.rows)list.add(new Option('#'+r[0]+' · '+sources[r[3]]+' · '+pitch(r),r[0]));
  for(const el of $('#edit').elements)if(el.id!=='undo')el.disabled=!take.rows.length;
  $('#play').disabled=!take.rows.length;
  $('#message').textContent=take.rows.length?note:'Eight bars of silence. Patch a source, then press Keep 8.';
  select(take.rows.find(r=>r[0]===id)?.[0]??take.rows[0]?.[0]);
}
function select(id){
  selected=id;
  const r=take.rows.find(r=>r[0]===id);
  $('#pick').value=id||'';
  $('#frame').max=take.length-1;
  $('#frame').value=r?.[1]??'';$('#a').value=r?.[5]??'';$('#b').value=r?.[6]??'';
  const type=r?r[4]&240:144;
  $('#aLabel').textContent=type===192?'Program':type===176?'CC':'Key';
  $('#bLabel').textContent=type===176?'Value':'Velocity';
  $('#b').disabled=type===192||!r;
  $('#later').disabled=!r||r[1]+480>=take.length;
  draw();
}
function edit(op){
  const result=call(op);
  if(result.error){$('#message').textContent='That edit would fall outside this phrase.';return}
  take=result;edited=JSON.stringify(take)!==JSON.stringify(saved);
  $('#undo').disabled=op==='undo';
  show(selected,op==='undo'?'Last change undone.':'Take updated. The rolling history is unchanged.');
}
function draw(){
  const svg=$('#notes'),x=f=>1024*f/take.length;
  const keys=take.rows.filter(r=>[128,144].includes(r[4]&240)).map(r=>r[5]);
  const low=Math.min(36,...keys),high=Math.max(79,...keys);
  const y=k=>20+(high-k)*108/(high-low);
  let html='';
  for(let i=0;i<8;i++){
    const at=i*128;
    if(i%2===1)html+=`<rect x="${at}" width="128" height="154" fill="#171a1f"/>`;
    html+=`<path d="M${at} 0v154" stroke="#394149"/>`;
    for(let b=1;b<4;b++)html+=`<path d="M${at+32*b} 18v117" stroke="#252930"/>`;
  }
  for(let k=36;k<high;k+=12)html+=`<path d="M0 ${y(k)+3}h1024" stroke="#24282e"/>`;
  html+='<path d="M0 135h1024" stroke="#343942"/>';
  // Match keys for the drawing only. The actual replay preserves every release.
  const active=take.opening.held.map(([,s,st,k])=>({s,st,k,at:0})),bars=[],marks=[];
  for(const [id,f,t,s,st,k,v] of take.rows){
    if((st&240)===144&&v)active.push({s,st,k,at:f,id});
    else if((st&240)===128||((st&240)===144&&!v)){
      const i=active.findIndex(n=>n.s===s&&n.k===k&&(n.st&15)===(st&15));
      if(i>=0)bars.push({...active.splice(i,1)[0],until:f});
      if(i<0||id===selected)marks.push([s,id,f,y(k)]);
    }else marks.push([s,id,f,141]);
  }
  for(const n of [...bars,...active]){
    const h=n.s===1?4:6,w=Math.max(4,x((n.until??take.length)-n.at));
    const a=Math.min(x(n.at),1024-4);
    html+=`<rect ${n.id?'data-id="'+n.id+'"':''} x="${a}" y="${y(n.k)+(n.s===1?3:0)}" height="${h}" width="${w}" rx="2" fill="${colors[n.s]}" opacity="${n.until===undefined?.67:1}" ${n.id&&n.id===selected?'stroke="white" stroke-width="2"':''}><title>${sources[n.s]} ${key(n.k)} · ${fmt(n.at)}</title></rect>`;
  }
  for(const [s,id,f,top] of marks){
    html+=`<rect data-id="${id}" x="${Math.min(x(f),1019)}" y="${top}" rx="2" width="6" height="8" fill="${colors[s]}" ${id===selected?'stroke="white" stroke-width="2"':''}/>`;
  }
  svg.innerHTML=html;
}
async function proof(){
  const target=$('#result');
  $('#test').disabled=true;
  target.textContent='Comparing…';
  // Isolate this diagnostic from the working performance and its edited take.
  const other=await createMemory();
  const cmd=line=>other.ccall('run','string',['string'],[line]);
  const results=[1,0,2].map(n=>{
    const run=JSON.parse(cmd('run 15 252 0 48 1 0 0 '+n));
    return {run,take:cmd('keep'),out:cmd('play 48')};
  });
  const a=results[0];
  const same=results.every(b=>b.run.written===174&&b.run.hash===a.run.hash&&
    b.run.accepted[2]===0&&b.take===a.take&&b.out===a.out);
  target.textContent=same?'Dial sent 0 → 12 → 4,108. Memory wrote 0 from Dial every time. All 174 writes have the same digest. The 68 events and replay match exactly.':'Difference detected.';
  $('#test').disabled=false;
}
async function boot(){
  const wasm=await createMemory();
  call=line=>JSON.parse(wasm.ccall('run','string',['string'],[line]));
  buildMatrix();
  $('#scene').onchange=example;
  $('#enabled').onchange=rerun;
  $('#keep').onclick=keep;
  $('#pick').onchange=e=>select(+e.target.value);
  $('#notes').onclick=e=>{if(e.target.dataset.id)select(+e.target.dataset.id)};
  $('#play').onclick=play;
  $('#edit').onsubmit=e=>{
    e.preventDefault();
    edit(['edit',selected,$('#frame').value,$('#a').value,$('#b').value].join(' '));
  };
  $('#later').onclick=()=>{
    const r=take.rows.find(r=>r[0]===selected);
    edit(['edit',selected,r[1]+480,r[5],r[6]].join(' '));
  };
  $('#remove').onclick=()=>edit('remove '+selected);
  $('#undo').onclick=()=>edit('undo');
  $('#test').onclick=proof;
  $('#json').onclick=()=>download('memory-1.json',JSON.stringify(take)+'\n','application/json');
  $('#mid').onclick=()=>download('memory.mid',midiFile(take),'audio/midi');
  example();keep();
  $('#loading').hidden=true;
  $('#studio').hidden=false;
  document.body.dataset.ready='true';
}
boot().catch(err=>{$('#loading').textContent='Unable to start the local MIDI engine.';console.error(err)});
