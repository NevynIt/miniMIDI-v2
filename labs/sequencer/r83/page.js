// Play the stored MIDI trace locally. No connection to the board.
const report=/*DATA*/{};
const $=s=>document.querySelector(s), $$=s=>Array.from(document.querySelectorAll(s));
const names={band:'Full band',play:'Play + rest',firstNote:'First note',remote:'Remote transport',
  rolling:'Unarmed Keep 8',keepEight:'Keep + edit burst',clock:'Lost clock',send:'Clock out'};
const captions={
  band:'The bell and hi-hat enter together at 360 ms. Keep 8 copies the whole band at the end.',
  play:'Play starts at frame 480. The first chord waits another 11,520 frames, preserving the 240 ms rest.',
  firstNote:'Two sources play D on the same frame. Four notes enter the take at tick zero, three reach the monitor.',
  remote:'An enabled port can stop, continue, set position and restart the band. Commands from the other port leave it alone.',
  rolling:'Ask during bar 10 without arming. Bars 2–9 survive with the opening key and pedal, then releases at +17 and +54 frames.',
  keepEight:'Frame 737,280 starts a burst of two 353-row copies, a move and an undo within four frames. Both 32-frame sinks miss here.',
  clock:'The clock drops out. Halo exits once at frame 368,640, then the band eases to 100 BPM after pulses return.',
  send:'The player waits for 20,000 frames, then sends 768 pulse callbacks to the two selected ports.'};
const profiles=[['baseline','R47','var(--salmon)'],['tuned','Cursor','var(--violet)'],['hot','Speed','var(--mint)']];
for(const [k,v] of Object.entries(names))$('#case').add(new Option(v,k));
let width=48, rows, stream, name, actions;
const fmt=x=>x.toLocaleString('en-US');
const us=cycles=>cycles/125;
LabPreview.bind($('#preview'), () => ({
  frames:rows[0].frames,
  render:(ctx,out)=>playNight(ctx,out,stream.midi)
}));
function change(){
  LabPreview.stop();
  name=$('#case').value;
  stream=report.trace[name];
  rows=profiles.map(([build])=>report.metrics.find(r=>r.case===name && r.block===width && r.build===build && r.sink===$('#sink').value));
  let f=0; actions=[];
  for(const s of report.input[name]){
    if(s.startsWith('advance ')) f+=Number(s.split(' ')[1]);
    else actions.push([f,s]);
  }
  $$('[data-w]').forEach(b=>b.setAttribute('aria-pressed',+b.dataset.w===width));
  const deadline=width*1e6/48000, scale=Math.max(deadline*1.12,...rows.map(r=>us(r.worst)))*1.02;
  $('#budget').textContent=deadline.toFixed(2)+' µs budget';
  $('#plot').style.setProperty('--stop',(100*deadline/scale)+'%');
  $('#plot').innerHTML=['Build','Time per block','Peak µs','Late'].map((x,i)=>'<div class="ylabel '+(i>1?'value':'')+'">'+x+'</div>').join('')+
    rows.map((r,i)=>{
      const [,label,paint]=profiles[i];
      return `<div class="legend" style="--paint:${paint}">${label}</div>
        <div class="rail" style="--paint:${paint};--width:${100*us(r.worst)/scale}%;--r:${3+2*i}"><i></i></div>
        <div class="value">${us(r.worst).toFixed(3)}</div><div class="value" data-late="${!!r.misses}">${r.misses}</div>`;
    }).join('');
  const [base,,fast]=rows, spare=deadline-us(fast.worst);
  $('#note').innerHTML='<b>'+fmt(base.blocks)+' service windows.</b> '+captions[name];
  $('#rows').textContent=fmt(base.midi);
  $('#kept').textContent=fmt(base.kept);
  $('#first').textContent=base.firstLate===null?'None':fmt(base.firstLate);
  $('#margin').textContent=(spare>=0?'+':'−')+Math.abs(spare).toFixed(1)+' µs';
  $('#margin').style.color=spare>0?'var(--mint)':'var(--salmon)';
  $('#miss').disabled=base.firstLate===null;
  $('#pos').max=base.blocks-1;
  focusBlock(base.firstLate===null?'old':'miss');
}
function focusBlock(key){
  const at={miss:rows[0].firstLate,old:rows[0].at,new:rows[2].at}[key];
  $('#pos').value=at/width;
  inspect(key);
}
function draw(at){
  const c=$('#grid'), d=window.devicePixelRatio||1, w=c.clientWidth,h=c.clientHeight;
  c.width=w*d;c.height=h*d;
  const g=c.getContext('2d');g.scale(d,d);
  const x=f=>f/rows[0].frames*(w-4)+2;
  for(const [f] of stream.bars) {
    g.fillStyle='#484a56';g.fillRect(x(f),0,1,h);
  }
  for(const [frame,tr,s,n,v,,port] of stream.midi){
    if((s&240)!==144||!v)continue;
    g.fillStyle=port===4?'#ffda80':['#ff987c','#b9acff','#8be8c0','#ffda80'][tr];
    g.fillRect(x(frame)-1,Math.max(3,Math.min(h-6,h-12-(n-36)*1.9)),Math.max(3,w/160),4);
  }
  g.fillStyle='#ffffff25';g.fillRect(x(at)-4,0,8,h);
  g.fillStyle='#fff';g.fillRect(x(at)-1,0,2,h);
}
function inspect(key){
  const at=Number($('#pos').value)*width, stop=at+width;
  for(const id of ['miss','old','new'])$('#'+id).setAttribute('aria-pressed',id===key);
  $('#time').textContent='Frame '+fmt(at)+' · '+(at/48000).toFixed(4)+' s · Block '+fmt(1+at/width)+
    (key==='miss'?' · First R47 miss':key==='old'?' · R47 peak':key==='new'?' · Speed peak':'');
  $('#events').replaceChildren();
  const contains=f=>at<=f&&f<stop;
  const chips=[];
  function show(f,label,kind){
    const tag=document.createElement('span');
    tag.textContent='+'+(f-at)+' '+label;
    tag.dataset.kind=kind;
    chips.push({f,tag});
  }
  for(const [f,cmd] of actions){
    if(contains(f))show(f,cmd,'action');
  }
  for(const [f,tr,s,a,b,,port] of stream.midi){
    if(!contains(f))continue;
    const type=s&240, attack=type===144&&b, note=['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'][a%12]+(Math.floor(a/12)-1);
    const msg=type===192?'PC '+a:type===176?'CC '+a+' · '+b:(attack?'On ':'Off ')+note;
    const lane=port===4?'Monitor':['Reed','Halo','Pocket','Take'][tr];
    show(f,lane+' '+msg,type===192?'program':attack?'attack':type===176?'control':'release');
  }
  for(const [f,mask] of stream.pulses)if(contains(f))show(f,'Clock · mask '+mask,'pulse');
  for(const [f,id,status] of stream.notices)if(contains(f))show(f,'Scene '+(status?'queued':'applied'),'action');
  // Stable sort preserves the board's MIDI order at a shared frame.
  for(const chip of chips.sort((a,b)=>a.f-b.f))$('#events').append(chip.tag);
  if(!chips.length)$('#events').textContent='No new commands or MIDI in this block.';
  draw(at);
}
function save(filename,text,type){
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([text],{type}));a.download=filename;a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),30000);
}
$('#pos').oninput=()=>inspect(null);
for(const key of ['miss','old','new']) $('#'+key).onclick=()=>focusBlock(key);
for(const b of $$('[data-w]'))b.onclick=()=>{width=+b.dataset.w;change()};
$('#case').onchange=$('#sink').onchange=change;
$('#csv').onclick=()=>save('R83-timing.csv',report.csv,'text/csv');
$('#trace').onclick=()=>save('R83-board.json',JSON.stringify(report.trace),'application/json');
$('#replay').onclick=()=>save('R83-input.json',JSON.stringify(report.input),'application/json');
window.addEventListener('resize',()=>draw(Number($('#pos').value)*width));
change();
document.body.dataset.ready='true';
