'use strict';
const $=s=>document.querySelector(s),all=s=>Array.from(document.querySelectorAll(s));
const apc=$('apc-key-25'),pad=$('#strip'),api=window.Crossing;
const sounds=['Tines','Script','Brass','Cascade','Velvet','Kit','Hybrid','Custom','Bass','Reed','Pad','Lead','Bell','Pluck','Organ','Glass'];
const labels=['','Lower','Store','Upper','Preset','Output','Channel','Bank low','Bank high','Voice −','Voice +','Reset pitch','−12','+12','−1','+1','Scale','Value','Arp','Phrase','Drums','Beat','Click','Meter','Tempo','Time','Accent','Page','Kit −','Kit +','Drum','Silent'];
const names=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
const held=new Map();
let state=[],view=0,slot=1,oct=4,layout='',last='',center=true;
function send(op,a=0,b=0,c=0){
  if(op===103 && state[10]===7 && b<40 && ((a&240)===144||(a&240)===128)){
    const item=library[(4-(b>>3))*8+b%8];
    if(item){
      if((a&240)===144 && c)setTimeout(item.load,0);
      return;
    }
  }
  api.act(op,+a,+b,+c)
}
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
  for(const touch of Array.from(fingers.values()))touch.release();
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
  $('#mixer').hidden=n>1;
  window.scrollTo(0,0)
}
all('nav button').forEach((b,i)=>b.onclick=()=>tab(i));
click('brand',()=>tab(0));
let muted=false;
click('sound',()=>state[1]?api.mute(!muted):api.sound(true));
function shutdown(){releaseTouches();api.sound(false)}
click('end',shutdown);click('shutdown',shutdown);
click('rec',()=>send(25,state[11]));
click('backing',()=>{kitReady();send(3,2)});
for(const id of ['levels','levelsAPC'])click(id,()=>{
  $('#mixer').open=true;$('#mixer').scrollIntoView();
});
click('samples',()=>{tab(3);$('#streams').scrollIntoView()});
click('start',()=>send(3,1));click('stop',()=>send(3,0));
click('panic',()=>{releaseTouches();send(1)});click('resume',()=>send(2));
const contacts=new Map();
function local(s,n){
  if(!(state[3]&(1<<s-1)))send(10,s,-1);
  const id=s*128+n;
  if(!contacts.has(id))send(12,s,n,101);
  contacts.set(id,(contacts.get(id)||0)+1);
  return ()=>{
    if(contacts.get(id)>1)contacts.set(id,contacts.get(id)-1);
    else {contacts.delete(id);send(12,s,n)}
  }
}
function note(n){return names[n%12]+(Math.floor(n/12)-1)}
let white=0;
for(let i=0;i<=12;i++){
  const sharp=names[i%12].length>1;
  const b=button('#manual',sharp?'':names[i%12]);
  if(sharp){b.className='sharp';b.style.left=(white*12.5-4)+'%'}else white++;
  b.setAttribute("aria-label",names[i%12])
}
sweep('#manual',i=>local(slot,(oct+1)*12+i));
click('down',()=>oct=Math.max(0,oct-1));click('up',()=>oct=Math.min(8,oct+1));
for(let i=1;i<=16;i++)button('#slots',i,()=>{
  choose(i);
  if(i===10&&state[265]===5)showDrums(true);
  else if(!$('#drums').hidden)showDrums(false);
});
function syncInstrument(){
  if(state[255+slot]!==7)$('#instrument').value=state[255+slot]
}
for(const option of $('#gm').options)sounds.push(option.text);
sounds.forEach((s,i)=>{if(i!==7)$('#instrument').add(new Option(s,i))});
click('load',()=>send(10,slot,-1));click('unload',()=>send(10,slot,-2));
click('apply',()=>{
  releaseTouches();
  if(slot===10&&+$('#instrument').value!==5&&!$('#drums').hidden){
    $('#drums').hidden=true;$('#keyboard').hidden=false;text($('#drumView'),'Drums')
  }
  send(10,slot,$('#instrument').value);
});click('solo',()=>send(10,slot,-1,1));

'MIDI|Audio|Mixer|Scenes|Steps|Play|Device|Files|FX|Macros|Edit|32 steps|Pages|Name|Library'.split('|').forEach((s,i)=>$('#page').add(new Option(s,i)));
$('#page').onchange=e=>send(19,0,e.target.value);
apc.addEventListener('midioutput',e=>send(102+e.detail.cable,...e.detail.bytes));
for(let i=0;i<32;i++)button('#steps',i+1,()=>send(6,i));
click('commands',()=>send(14,!state[24]));click('pedal',()=>send(15,!state[25]));
click('lights',()=>send(16,!state[38]));click('kit',kitReady);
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
click('bootOpen',()=>file(7));
click('factory',()=>file(0));click('save',()=>file(1,$('#store').value));
click('recall',()=>file(2,$('#store').value));click('boot',()=>file(3));
click('open',()=>file(4));click('export',()=>file(5));
click('wave',()=>file(4,$('#target').value));
click('library',()=>file(4,$('#target').value,$('#bank').value,$('#preset').value));
click('glide',()=>{
  releaseTouches();
  const on=pad.classList.toggle('glide');
  hit($('#glide'),on);text($('#glide'),on?'Swipe to scroll':'Swipe to play');
  layout='';
});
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
    }
    sweep('#strip',i=>{
      const n=s[20]+i;
      send(13,n,102);return ()=>send(13,n)
    });
    if(!pad.classList.contains('glide')){
      pad.onpointermove=null;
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
const drumNames=['Kick','Tick','Snare','Clap','Low','Tom','Hat','Air'];
const fingers=new Map();
function sweep(parent,start){
  const root=$(parent);
  function release(id){
    const touch=fingers.get(id);
    fingers.delete(id);
    if(!touch)return;
    if(touch.end)touch.end();
    if(touch.el && !Array.from(fingers.values()).some(t=>t.el===touch.el))touch.el.classList.remove('hit');
  }
  function move(e,el){
    const id=e.pointerId,old=fingers.get(id);
    if(old&&old.el===el)return;
    release(id);
    const touch={el,release:()=>release(id)};
    fingers.set(id,touch);
    if(!el)return;
    el.classList.add('hit');
    touch.end=start(+el.dataset.index);
  }
  root.onpointerdown=e=>{
    const el=e.target.closest('button');
    if(!el||e.button!==0)return;
    e.preventDefault();root.setPointerCapture(e.pointerId);move(e,el)
  };
  root.onpointermove=e=>{
    if(!fingers.has(e.pointerId))return;
    const hit=document.elementFromPoint(e.clientX,e.clientY);
    move(e,hit&&root.contains(hit)?hit.closest('button'):null);
  };
  root.onpointerup=root.onpointercancel=root.onlostpointercapture=e=>release(e.pointerId);
  root.oncontextmenu=e=>e.preventDefault();
  Array.from(root.children).forEach((el,i)=>{
    el.dataset.index=i;
    el.onclick=e=>{if(!e.detail)start(i)()};
  });
}
function choose(i){
  slot=i;
  if(!(state[3]&(1<<i-1)))send(10,i,-1);
  syncInstrument();
}
function kitReady(){
  if(state[265]!==5)send(10,10,5);
  else if(!(state[3]&512))send(10,10,-1);
}
function showDrums(on){
  releaseTouches();
  $('#drums').hidden=!on;
  $('#keyboard').hidden=on;
  text($('#drumView'),on?'Keyboard':'Drums');
  if(!on&&slot===10)choose(1);
  if(on){kitReady();slot=10;syncInstrument()}
}
click('drumView',()=>showDrums($('#drums').hidden));
for(let i=0;i<8;i++)button('#banks',i+1,()=>send(30,i));
for(const name of drumNames)button('#hits',name);
sweep('#hits',i=>{kitReady();return local(10,36+i)});
click('drumRec',()=>send(25,0));
const library={};
function openSong(i){
  if(confirm('Open '+$('#song').options[i].text+'? Unsaved edits in the current project will be lost.')){
    $('#song').selectedIndex=i;
    showDrums(false);slot=1;file(6,i)
  }
}
click('songLoad',()=>openSong($('#song').selectedIndex));
Array.from($('#song').options).forEach((o,i)=>{
  const load=()=>openSong(i);
  button('#songs',o.text,load);
  library[i+1]={label:['Glass','Moon','Red','Room'][i],load};
});
for(let i=1;i<=16;i++)$('#targetSlot').add(new Option(i,i));
function loadSound(i){
    releaseTouches();
    slot=+$('#targetSlot').value;
    if(!$('#drums').hidden && (slot!==10||i!==5))showDrums(false);
    slot=+$('#targetSlot').value;
    send(10,slot,i);
    $('#instrument').value=i;
    if(view===5){tab(0);if(i===5&&slot===10)showDrums(true)}
}
for(const [i,name] of [[0,'Tines'],[16,'Piano'],[2,'Brass'],[40,'Nylon guitar'],[3,'Cascade'],[56,'Violin'],[6,'Hybrid'],[64,'Strings'],[8,'Bass'],[32,'Organ'],[5,'Kit'],[144,'GM drums']]){
  button('#picks',name+' · '+(i>=16?'GM':i===8||i===5?'PCM':'Synth'),()=>{
    loadSound(i);if(i===144)oct=2;
  });
}
click('loadGM',()=>{
  const i=+$('#gm').value;
  loadSound(i);
  if(i>=144)oct=2;
});
sounds.slice(0,16).forEach((name,i)=>{
  if(i===7)return;
  const load=()=>loadSound(i);
  button('#patches',name,load);
  library[9+Math.floor(i/7)*8+i%7]={label:name.slice(0,5),load};
});
let mixBank=-1;
function drawMix(bank){
  mixBank=bank;
  $('#trims').textContent='';
  drumNames.forEach((name,i)=>{
    const row=document.createElement('label'),r=document.createElement('input'),v=document.createElement('output');
    row.className='row';row.textContent=name;
    const index=bank*8+i;
    r.type='range';r.min=0;r.max=100;r.value=api.drumLevel(index);
    v.value=r.value+'%';
    r.oninput=()=>{v.value=r.value+'%';send(32,index,r.value)};
    row.appendChild(r);row.appendChild(v);$('#trims').appendChild(row);
  })
}
click('unity',()=>all('#trims input').forEach(r=>{r.value=100;r.oninput()}));
function gridMode(on){
  releaseTouches();
  $('#deck').hidden=on;$('#padGrid').hidden=!on;
  $('#wide').hidden=on;$('#labels').hidden=on;
  text($('#gridView'),on?'APC':'Grid');
  last='';panelKey='';
}
click('gridView',()=>gridMode($('#padGrid').hidden));
for(let i=0;i<40;i++)button('#padGrid',i+1);
sweep('#padGrid',i=>{
  const n=(4-(i>>3))*8+i%8;
  send(103,144,n,127);return ()=>send(103,128,n,0)
});

const tracks=[10,2,1,3,4,5,6,7];
const letters='ABCDE';
for(let i=0;i<5;i++)$('#scenePick').add(new Option(letters[i],i));
tracks.forEach((id,i)=>$('#partPick').add(new Option(id,i)));
function showLength(){
  const n=state[346+Number($('#scenePick').value)];
  $('#duration').value=n>0?n:'';
}
$('#scenePick').onchange=showLength;
function orderText(s){
  return Array.from({length:Math.max(0,s[344])},(_,i)=>letters[(s[345]>>(3*i))&7]).join('');
}
$('#arrange').ontoggle=()=>{
  if($('#arrange').open){showLength();$('#order').value=orderText(state)}
};
click('editPart',()=>{
  if(state[6])return alert('Stop playback first');
  send(33,$('#partPick').value,$('#scenePick').value);
  $('#arrange').open=false;gridMode(true);
});
click('resizeScene',()=>{
  const n=Number($('#duration').value);
  if(!Number.isInteger(n)||n<1||n>32)return alert('Use 1–32 steps');
  send(35,$('#scenePick').value,n);
});
click('setChain',()=>{
  const order=$('#order').value.toUpperCase().replace(/[ ,–-]/g,'');
  if(!/^[A-E]{1,8}$/.test(order))return alert('Use 1–8 letters A–E');
  send(34,Array.from(order).reduce((n,c,i)=>n|(letters.indexOf(c)<<(3*i)),0),order.length);
});
for(const [name,keys] of [['Dm7',[2,5,9,12]],['G7',[-5,-1,2,5]],['Cmaj7',[0,4,7,11]],['Am7',[-3,0,4,7]]]){
  hold(button('#chords',name),()=>{
    const ends=keys.map(n=>local(slot,12*(oct+1)+n));
    return ()=>ends.forEach(end=>end());
  })
}
const channels=tracks.map((id,i)=>{
  const row=document.createElement('div');row.className='row';
  row.innerHTML='<span></span><input type="range" min="0" max="127" aria-label="Slot '+id+' volume"><output></output><button>Mute</button>';
  $('#channels').appendChild(row);
  const [name,r,value,mute]=row.children;
  r.oninput=()=>{value.value=r.value;send(28,i,r.value)};
  mute.onclick=()=>send(28,i,!(state[328]&(1<<i)),1);
  return s=>{
    text(name,id+' '+sounds[s[255+id]]+((s[3]&(1<<id-1))?'':' (off)'));
    if(!r.matches(':active'))r.value=s[320+i];
    value.value=r.value;
    const off=!!(s[328]&(1<<i));hit(mute,off);text(mute,off?'Unmute':'Mute');
  }
});
function fit(){
  const scale=Math.min(1,(innerHeight-48)/apc.offsetHeight);
  apc.style.transform=document.body.classList.contains('full')?
    'translateX('+Math.max(0,(innerWidth-apc.offsetWidth*scale)/2)+'px) scale('+scale+')':'';
}
window.addEventListener('resize',fit);
click('wide',()=>{
  releaseTouches();
  const on=document.body.classList.toggle('full');
  text($('#wide'),on?'Exit':'Fullscreen');api.landscape(on);requestAnimationFrame(fit);
});
let showLabels=false;
click('labels',()=>{showLabels=!showLabels;$('#labels').setAttribute('aria-pressed',String(showLabels));hit($('#labels'),showLabels)});
click('copy',()=>send(29,0));click('paste',()=>send(29,1));
function locationName(token){
  if(token<0)return '';
  return 'Slot '+tracks[(token>>8)&7]+' '+String.fromCharCode(65+((token>>5)&7))+(token>=4096?'':' step '+(token%32+1));
}
function padName(s,i){
  const c=i%8,r=i>>3,t=tracks[c],n=c+1;
  switch(s[10]){
    case 0:return ['Key','Aux','Seq','USB','Pad'][r]+t;
    case 1:return ['Main','Cue','Rec','X','Y'][r]+t;
    case 2:return 'S'+t;
    case 3:return 'S'+t+'ABCDE'[r];
    case 4:return r===4?'B'+n:t+'·'+(s[8]+r+1);
    case 5:return r?'Hit '+(i-7):'Kit '+n;
    case 6:return r===0?'S'+t:r===1?(sounds[c]||'').slice(0,4):['','','Tone','Atk','Rel'][r]+n;
    case 7:return library[i]?library[i].label:i===39?'Back':c===0?['Save','Load','Song'][r]||'':'';
    case 9:return r===4?String(80+8*c):r===3?'':['Get','Set','Pre'][r]+n;
    case 10:return ['Copy','Paste','Clear'][i]||'';
    case 11:return r?String(i-7):'S'+t;
    case 12:return i===12?'Lib':i>12?'': $('#page').options[i]?$('#page').options[i].text.slice(0,5):'';
    case 13:return Array.from('ABCDE123FGHIJ456KLMNO789PQRST←0⌫UVWXYZ_✓')[i];
    case 14:return i<16?'S'+(i+1):i<23?sounds[i-16].slice(0,4):i>=32?['Back','Prev','Next','Low','High','Only','Off','Load'][c]:'';
    default:return String(i+1);
  }
}
let panelKey='';
function controls(s){
  const key=[showLabels,s[45],s[8],s[10],s[11],s[12],s.slice(329)].join();
  if(key===panelKey)return;
  panelKey=key;
  const root=apc.shadowRoot;
  root.querySelectorAll('.pad .cap').forEach((el,i)=>{
    const label=padName(s,i);
    text($('#padGrid').children[i],label);
    text(el,showLabels?label:'');
    el.style.color='#111';el.style.textShadow='0 0 2px white';
    el.parentElement.setAttribute('aria-label',label||'Unused');
  });
  root.querySelectorAll('.knob').forEach((el,i)=>{
    const bank=s[337],v=s[329+i];
    const title=i===7?'Main':s[10]===14?['Move','Page','Bank'][i]||'':bank===3?
      ['Tone','Atk','Rel','Lvl','Pan','FX X','FX Y'][i]:tracks[i]+' '+['Vol','Pan','X','','Y'][bank];
    const value=s[10]===14&&i!==7?s[12]:v;
    text(el.querySelector('.legend'),title?title+' '+value:'');
    el.querySelector('.cap').style.transform='rotate('+(value*2-127)+'deg)';
  });
  $('#edits').hidden=![3,4,11].includes(s[10]);
  $('#paste').disabled=s[340]!==Number(s[10]===3);
  const src=locationName(s[342]);
  text($('#where'),s[338]===0?'Tap source':s[338]===1?src+' → '+(s[339]<0?'tap destination twice':'confirm '+locationName(s[339])):
      src+(s[343]>=0?' → '+locationName(s[343]):''));
  text($('#help'),({
    2:'Choose a slot by column. Open Track mixer for volume and mute.',
    4:'Columns are slots. Top four rows are steps. Bottom row browses beats when stopped.',
    7:'Top row 2–5 opens songs. Rows below load instruments into the slot chosen in Files. Column one uses temporary storage.',
    9:'Rows recall, capture, choose preset, unused, tempo. Capture twice to replace. Snapshots last for this session.',
    11:'Top row selects a slot. Four rows below edit steps 1–32.'
  })[s[10]]||'Drag knobs vertically. Shift opens Pages.');
}
let selected=api.selected();
function paint(){
  if(document.hidden)return;
  const [s,lamps,peak,underruns,msg,usb,silent,recovery]=JSON.parse(api.snapshot());
  text($('#autosave'),recovery||'');
  const first=!state.length;state=s;
  if(first||+$('#instrument').dataset.applied!==s[255+slot]){
    syncInstrument();$('#instrument').dataset.applied=s[255+slot]
  }
  if(view===0&&!$('#drums').hidden){
    if(mixBank!==s[45])drawMix(s[45]);
    Array.from($('#banks').children).forEach((b,i)=>hit(b,s[45]===i));
    text($('#drumRec'),s[30]>=0?'End take':'Record drums');
  }
  if(first && selected){
    const previous=JSON.parse(selected);
    slot=previous.slot;oct=previous.oct;
    tab(previous.view);
    if(previous.drums){
      $('#drums').hidden=false;$('#keyboard').hidden=true;text($('#drumView'),'Keyboard');
    }
    if(previous.grid)gridMode(true);
    if(previous.labels)$('#labels').click();
    syncInstrument();
  }
  const screen=JSON.stringify({view,slot,oct,labels:showLabels,grid:!$('#padGrid').hidden,drums:!$('#drums').hidden});
  if(screen!==selected){api.select(screen);selected=screen}
  muted=silent;
  $('#shutdown').hidden=!s[1];
  $('header').classList.toggle('running',!!s[1]);
  text($('#sound'),s[1]?(muted?'Unmute':'Mute'):'Enable sound');
  if($('#mixer').open)channels.forEach(update=>update(s));
  text($('#rec'),s[30]>=0?'End take':'Record');
  $('#level i').style.width=Math.min(100,peak/120)+'%';
  text($('#notice'),msg);hit($('#start'),s[6]);hit($('#resume'),s[2]);
  text($('#stats'),'48 kHz stereo · '+s[5]+' voices · '+s[4]+' instruments · '+underruns+' underruns');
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
      Array.from($('#padGrid').children).forEach((el,i)=>{
        const led=apc.led((4-(i>>3))*8+i%8);
        el.style.background=led&&led.color?led.color:'';
        el.style.color=led&&led.color?'#111':'';
      });
      apc.setKeyLights(f.subarray(220));last=lamps
    }
    controls(s);$('#page').value=s[10];
    text($('#orderNow'),'Chain · '+(orderText(s)||(s[344]<0?'Mixed tracks':'None'))+
      '   |   '+Array.from(letters,(c,i)=>c+' '+(s[346+i]>0?s[346+i]:'mixed')).join(' · '));
    text($('#position'),'Step '+(s[7]+1)+' · Beat '+(s[9]+1)+' · Slot '+(s[10]===14?s[12]:tracks[s[11]])+' · '+letters[s[341]]);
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
    text($('#usb'),usb);hit($('#thru'),s[43]);
    const input=+$('#direction').value===21,n=+$('#channel').value;
    const mask=n?s[(input?223:303)+n]:s[input?42:44];
    let list=[];for(let i=0;i<16;i++)if(mask&(1<<i))list.push(i+1);
    text($('#mapping'),'Applied → '+(list.join(', ')||'none')+' · last slot '+s[32]+' · '+s[31]+' events')
  }
}
/*deps/legacy.js*/
const dialStyle=document.createElement('style');
dialStyle.textContent=`
.pad .cap{display:flex;align-items:center;justify-content:center}
.knob .cap:after{content:"";position:absolute;top:0;left:45%;width:10%;height:43%;background:#ffbf78;box-shadow:0 0 1px black}
@supports not (height:1cqw){
  .knob .cap{width:3.5vw;height:3.5vw;left:0;right:0;background:#333}
  @media(max-width:545px){
    .right{grid-template-rows:15vw 13vw}
    .knobs{grid-template:1fr / repeat(8,1fr);height:100%}
    .transport{grid-template:1fr / repeat(6,1fr);width:84%}
    .model{display:none}
    .knob .cap{width:7vw;height:7vw}
    .knob .legend{white-space:normal;line-height:1;font-size:2.1vw}
  }
}`;
apc.shadowRoot.appendChild(dialStyle);
paint();setInterval(paint,90);
