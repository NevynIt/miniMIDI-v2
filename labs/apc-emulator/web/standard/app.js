'use strict';
const $=id=>document.getElementById(id);
const apc=$('apc');
const colors={mint:32,blue:36,amber:8,rose:56,violet:48,gray:3};
const layerColors=['mint','blue','violet','amber','rose'];
const lightColors=['#60ebc0','#7ccaff','#ba9df6','#ffc16d','#ff8c9a'];
const pageColors=['mint','blue','amber','violet','rose','mint','gray'];
const shadowStyle=document.createElement('style');
shadowStyle.textContent=[
  ':host([guided]) .top {display:none}',
  ':host([guided]) .deck {padding:0; border:none; background:none; box-shadow:none}',
  ':host([guided]) .keybed{height:clamp(96px,min(16cqw,14vh),150px);margin:0;box-shadow:none}',
  ':host([guided]) .key {font-size:clamp(9px,1.35cqw,12px)}',
  '.key[data-midi]{outline:max(2px,.27cqw) solid #fb6550;outline-offset:-.16cqw;background:linear-gradient(#c0bdbd,#ffdbcc);color:#111}',
  '.black[data-midi]{background:#70332f;color:white}'
].join('');
apc.shadowRoot.append(shadowStyle);
let page=0, half=0, target=-1, picker=false, note=60, head=-1, timer=null, recording=false;
let held=false, serial=0, pending=null, running=false, restored=false;
const patch={midi:{from:0,to:0},audio:{from:0,to:0}};
const dataKey='minimidi.standard.v1.';
const ledOrder=i=>(4-Math.floor(i/8))*8+i%8;
const level=()=>Math.round(part().volume*100);
const monitor=()=>engine.midiLog.map(e=>'<div class="message"><b>'+escapeRack(e.port)+'</b> '+pitch(e.note)+' <span>'+(e.velocity?'On · '+e.velocity:'Off')+'</span></div>').join('') || '<p>External notes appear here.</p>';
const read=key=>{try{return localStorage.getItem(key)}catch{return null}};
const captions=initCaptions(apc,$('captions'));
function btn(id,label,on=false,other=''){
  return '<button data-do="'+id+'" aria-pressed="'+on+'" '+other+'>'+label+'</button>';
}
function notice(msg,warning=false){
  $('feedback').textContent=msg;
  $('feedback').classList.toggle('warning',warning);
}
function switchPage(p){
  steps.cancel();
  page=p; target=-1; picker=false; pending=null;
  if(page===2){note=steps.pitchFor(slot);half=slot>>3}
  notice(''); draw();
}
function choose(i){
  slot=i; half=slot>>3; target=-1;
  rebuild();
  if(page===2) note=steps.pitchFor(slot);
  notice('Slot '+padNumber(slot)+(rack.follow?' · APC keys follow':' · APC routes fixed'));
}
function changeHalf(){
  half=1-half;
  notice('Select a slot in '+(half?'09–16':'01–08')+'. Slot '+padNumber(slot)+' stays in focus.');
}
function labelLayer(i){return voices[part().layers[i]]||'Empty'}
function labelFx(i){return insertName(part(),i)}
function setLayer(i){
  const s=part(), id=s.layers[i];
  if(id===null) {notice('Choose a sound in Assign first.');return}
  if(!available(id)) {notice('This sound needs the SD card.');return}
  toggle(s.enabled,i);
  engine.update(slot);
  notice(voices[id]+(s.enabled.includes(i)?' on':' off')+(isMidi(id)?' · MIDI output':''));
}
function setFx(i){
  if(part().inserts[i]===null){ notice('Assign an effect first.');return }
  toggle(part().active,i);
  engine.update(slot,i>=4);
  notice(labelFx(i)+(part().active.includes(i)?' on':' off'));
}
function assign(id){
  const s=part(), layer=target<16, index=layer?target:target-16;
  const list=layer?s.layers:s.inserts, active=layer?s.enabled:s.active;
  list[index]=id;
  if(!layer&&s.values) s.values[index]=null;
  if(id===null && active.includes(index)) toggle(active,index);
  engine.update(slot,!layer&&index>=4);
  notice((layer?'Layer ':'Insert ')+padNumber(index)+' · '+(layer?labelLayer(index):labelFx(index)));
  target=-1;
}
function testInput(){
  const type=page===3?'midi':'audio';
  const i=patch[type].from;
  if(type==='audio') engine.ping(i);
  else {
    const key='test'+serial++;
    engine.press(key,60,92,i);
    setTimeout(()=>{engine.release(key); meter()},540);
  }
  notice('Test · '+sourceName(type,i)+(engine.sounding()?'':' · Sound off'));
}
function follow(){
  rack.follow=!rack.follow;
  rebuild();
  if(rack.follow) patch.midi.to=slot;
  notice(rack.follow?'APC keys follow the selected slot.':'APC keys use fixed cables.');
}
function selectSource(type,i){
  const p=patch[type];
  p.from=i;
  p.to=type==='midi'&&i===0&&rack.follow?slot:rack[type].find(r=>r.from===i)?.to??0;
}
function editCable(type,action,{from,to}=patch[type]){
  if(type==='midi' && from===0 && rack.follow){
    notice('Switch Follow off to edit fixed APC cables.'); return;
  }
  const route=cable(type,from,to);
  if(action==='switch'){
    if(route) rack[type].splice(rack[type].indexOf(route),1);
    else {
      rack[type].push({from,to,fx:[]});
      try{channelTable(rack)}catch(e){rack[type].pop();notice(e.message,true);return}
    }
    notice(sourceName(type,from)+(route?' disconnected from ':' → ')+targetName(type,to));
  } else if(!route){
    notice('Connect this route before adding inserts.'); return;
  } else if(action==='clear') route.fx=[];
  else if(action==='reverse') route.fx.reverse();
  else toggle(route.fx,action);
  rebuild();
  if(type==='audio') engine.connectBus();
}
function padAction(i){
  if(studio.active){studio.pad(i);return}
  if(picker){
    if(i<6) switchPage(i);
    else {picker=false;draw()}
    return;
  }
  if(page===1 && target!==-1){
    if(target<16) assign(bankIDs(bank)[i]);
    else if(i<8) assign(i);
    else if(i===32) assign(null);
    else if(i===39) target=-1;
  } else if(page<2 && i<8) choose(half*8+i);
  else if(page===0&&panelB.active) panelB.press(i);
  else if(page===0){
    if(i<24) setLayer(i-8);
    else if(i<32){part().limit=i-23;engine.update(slot);notice('Up to '+part().limit+' notes together.')}
    else setFx(i-32);
  } else if(page===1){
    if(i<32){target=i-8;notice('Choose a replacement or go back.')}
  } else if(page===2){
    steps.down(i);steps.up(i);return;
  } else if(page===3){
    if(i<8) selectSource('midi',i);
    else if(patch.midi.from===0&&rack.follow) notice('Switch Follow off to choose an APC destination.');
    else if(i<32) patch.midi.to=i-8;
    else editCable('midi',i-32);
  } else if(page===4){
    if(i<23) selectSource('audio',i);
    else if(i>=24 && i<31) patch.audio.to=i-24;
    else if(i>=32) editCable('audio',i-32);
  } else if(page===5) selectFile(i);
  draw();
}
let library=false, exampleIndex=0;
const exampleRows=['Set A','Set B','Rack','Song'];
function toggleLibrary(){
  library=!library;
  pending=null;
  notice('');
}
function selectFile(i){
  if(i>=32){
    if(i<32+banks.length){
      const next=i-32;
      pending=null;
      if(next&&!sd){notice('Insert an SD card to use this bank.');return}
      if(next!==bank){stopAll();bank=next}
      notice(banks[bank]+' · Ready in Assign. Playing slots keep their assignments.');
    }else if(i===35) toggleLibrary();
    else if(i===38) pending=null;
    else if(i===39) confirmFile();
    return;
  }
  if(library){
    exampleIndex=i%8;
    pending={type:'example',index:exampleIndex,row:i>>3};
    return;
  }
  const kind=i<16?'rack':'song', save=Boolean(i&8), index=i%8;
  const key=dataKey+kind+index;
  pending=null;
  if(!sd || (!save&&!read(key))) {notice('No saved '+kind+' here.');return}
  pending={type:kind,index,save,key};
}
function pendingLabel(){
  if(!pending) return library?'Select an example':'Select a file action';
  if(pending.type==='example') return examples[pending.index].name+' · '+exampleRows[pending.row];
  const verb=pending.save?(read(pending.key)?'Overwrite':'Save'):'Load';
  return verb+' '+pending.type+' '+padNumber(pending.index);
}
function confirmFile(){
  if(!pending) return;
  const {type,index,key,save,row}=pending;
  const label=pendingLabel();
  if(type==='example'){
    const fresh=makeExample(index);
    stopAll();
    if(row!==3){rack=fresh.rack;mixReset();choose(0)}
    if(row!==2){
      song=fresh.song;
      if(row===1) song.selected.fill(1);
      $('tempo').value=song.tempo;
      steps.reset();
    }
    notice(label+' loaded. '+(row===2?'Current song kept.':row===3?'Current rack kept.':'Press Play to listen.'));
  }else if(save){
    try{
      const data=type==='rack'?rack:song;
      localStorage.setItem(key,JSON.stringify({version:2,data}));
      notice(label+' · Saved in this browser.');
    }catch{notice('Storage unavailable. No file was saved.')}
  }else{
    try{
      const stored=JSON.parse(read(key));
      if(!validFile(type,stored)) throw Error('Invalid snapshot');
      stopAll();
      if(type==='rack'){
        rack=stored.data;
        mixReset();
      }else{
        song=restoreSong(stored); $('tempo').value=song.tempo;steps.reset();
      }
      notice(label+(type==='song'?' · Current rack kept.':' · Current song kept.'));
    }catch{notice('Unable to open the saved file.')}
  }
  pending=null;
}
function mixReset(){
  rebuild();
  engine.connectBus();
}
function changeSD(){
  stopAll(); sd=!sd; pending=null;
  rebuild();
  if(!sd) bank=0;
  notice(sd?'SD inserted.':'SD removed · Missing sounds stay assigned and dim.');
}
function toggleChord(){
  held=!held;
  [60,64,67,71].forEach((n,i)=>{
    const key='chord'+i;
    if(held) engine.press(key,n); else engine.release(key);
  });
  $('chord').setAttribute('aria-pressed',held);
  $('chord').textContent=held?'Release chord':'Hold chord';
  notice(held?'Cmaj7 · Four notes requested':'Chord released');
  meter();
}
function tick(){
  head=(head+1)%32;
  steps.tick();
  meter();
  timer=setTimeout(tick,15000/song.tempo);
}
function transport(){
  if(running) {
    running=false;recording=false;clearTimeout(timer);head=-1;
    steps.stop();
  }else{
    running=true;tick();
  }
  draw();
}
function stopAll(){
  steps.cancel();
  if(running) transport();
  recording=false;
  apc.releaseAll();
  apcKeys.reset();
  midiKeyboard.reset();
  if(held) toggleChord();
  engine.panic(); notice('All notes released.');draw();
}
function record(){
  recording=!recording;
  notice(recording?'Armed · Play to record into the current slot.':'Recording off.');
}
function setSound(on,persist=true){
  try{engine.enable(on)}
  catch{notice('Audio is unavailable in this browser.'); return}
  $('sound').textContent=on?'Mute sound':'Enable sound';
  $('sound').setAttribute('aria-pressed',on);
  if(persist){try{localStorage.setItem('minimidi.sound',on?'on':'off')}catch{}}
  meter();
}
// One owner per keybed and MIDI channel. A pedal or release on one input
// must leave the same pitch on other inputs and the sequencer untouched.
function keyboardChannel(index=0){
  const notes=new Map();
  let pedal=false;
  function release(n){
    const key=notes.get(n);
    if(!key) return;
    steps.keyUp(key);
    engine.release(key);
    notes.delete(n);
  }
  function reset(){
    pedal=false;
    for(const n of notes.keys()) release(n);
  }
  function receive(status,n,v){
    const kind=status&240;
    if(kind===144&&v){
      release(n);
      const key={down:true,channel:index+1};
      notes.set(n,key);
      note=n;
      if(page===2&&!picker) engine.press(key,n,v,0,steps.keyDown(n,v,key));
      else{
        engine.press(key,n,v);
        if(recording&&running&&!studio.active){steps.recordNote(n,v);routeView.paint()}
      }
    }else if(kind===128||kind===144){
      const key=notes.get(n);
      if(!key) return false;
      key.down=false;
      if(pedal) steps.keyUp(key);
      else release(n);
    }else if(kind===176&&(n===64||n===121)){
      pedal=n===64&&v>=64;
      if(!pedal) for(const [pitch,key] of notes) if(!key.down) release(pitch);
    }else if(kind===176&&(n===120||n===123)) reset();
    else return false;
    if(page===2&&!picker){
      if(kind===144&&v) draw();
      else drawPads();
    }
    meter();
    return true;
  }
  return {receive,reset,down:n=>notes.get(n)?.down};
}
const apcKeys=keyboardChannel();
const midiKeyboard=initMidiKeyboard();
function panelEvent(status,n,v){
  if(studio.active){
    studio.panel(status,n,v);
    if((status&240)===176&&n>=48&&n<56) studio.turn(n-47,v>63?v-128:v);
    if((status&240)!==144||!v) return;
    if(n<40) studio.pad(ledOrder(n));
    else if(n===83||n===84) studio.turnPage(n===83?-1:1);
    else if(n===91&&!$('play').hidden) transport();
    else if(n===81) stopAll();
    return;
  }
  if((status&240)===176&&n>=48&&n<56){
    const i=half*8+n-48;
    const s=rack.slots[i];
    s.volume=clamp(s.volume+(v>63?v-128:v)*.025,0,1);
    engine.update(i); notice('Slot '+padNumber(i)+' · Level '+Math.round(s.volume*100)+'%');
    if(i===slot&&$('level')){
      $('level').textContent=level()+'%';
      $('volume').value=level();
    }
    captions.controls(); routeView.paint();
    return;
  }
  if(![128,144].includes(status&240)) return;
  const on=(status&240)===144&&!!v;
  if(page===2){
    if(n===98){steps.shiftKey(on);return}
    if(!picker){
      if(n<40){
        const i=ledOrder(n);
        if(on) steps.down(i); else steps.up(i);
        return;
      }
      if(n>=82&&n<=86){steps.side(n-82,on);return}
      if(on&&steps.shift&&(n===66||n===67)){steps.shiftPattern(n===66?-1:1);return}
    }
  }
  if(!on) return;
  if(n<40) {padAction(ledOrder(n));return}
  else if(n>=64 && n<70) {switchPage(n-64);return}
  else if(n===70 || n===71){half=n-70}
  else if(n===98) picker=!picker;
  else if(n===91) {transport();return}
  else if(n===93) record();
  else if(n===81) {stopAll();return}
  else if(n===82 && page<=2 && target===-1) changeHalf();
  else if(n===83 || n===84){
    const d=n===83?-1:1;
    if(page===3 || page===4){
      const type=page===3?'midi':'audio';
      selectSource(type,(patch[type].from+d+(page===3?8:23))%(page===3?8:23));
    }else if(page===5) selectFile(32+(bank+d+(sd?3:1))%(sd?3:1));
    else if(page===1 && target>=0) target=(target+d+24)%24;
    else choose((slot+d+16)%16);
  } else if(n===85&&page===0){panelB.active=!panelB.active}
  else if(n===85){
    if(page===3&&patch.midi.from===0) follow();
    else {target=-1;pending=null;picker=false}
  } else if(n===86){
    if(page===5) confirmFile();
    if(page===3||page===4) editCable(page===3?'midi':'audio','switch');
    if(page===1&&target!==-1) assign(null);
  }
  draw();
}

// Build one pad map for both presentations. Selection rings and row headings
// are teaching aids. Every musical action below has a physical pad address.
let pads=[], headings=[];
function pad(i,name,tone='mint',lit=false,detail='',state='ready',focused=false){
  pads[i]={name,tone,lit,detail,state,focused};
}
function slotRow(){
  range(8).forEach(i=>{
    const n=8*half+i;
    const count=rack.slots[n].enabled.length;
    pad(i,padNumber(n),'mint',n===slot,n===9?'Drums':count?count+' on':'',count||slot===n?'ready':'idle');
  });
}
function layerTile(i,index,edit){
  const s=part(), id=s.layers[index];
  if(id===null) {pad(i,'—','gray',false,'','empty');return}
  pad(i,labelLayer(index),layerColors[family(id)],s.enabled.includes(index),
    available(id)?(edit?'L'+padNumber(index):families[family(id)]):'No SD',available(id)?'ready':'dim');
}
function insertTile(i,index){
  if(part().inserts[index]===null){pad(i,'—','gray',false,'','empty');return}
  pad(i,labelFx(index),index<4?'violet':'rose',part().active.includes(index),index<4?'MIDI':'Audio');
}
function playLayout(){
  slotRow();
  if(panelB.active) return panelB.layout();
  headings=['Slot','Layers 1–8','Layers 9–16','Polyphony','Inserts'];
  range(16).forEach(i=>layerTile(i+8,i,false));
  range(8).forEach(i=>{
    pad(24+i,String(i+1),'amber',i<part().limit,'', 'ready',i+1===part().limit);
    insertTile(32+i,i);
  });
}
function assignLayout(){
  if(target===-1){
    headings=['Slot','Layers 1–8','Layers 9–16','Inserts',''];
    slotRow();
    range(16).forEach(i=>layerTile(i+8,i,true));
    range(8).forEach(i=>insertTile(24+i,i));
  } else if(target<16){
    headings=families;
    bankIDs(bank).forEach((id,i)=>pad(i,voices[id],layerColors[family(id)],id===part().layers[target],padNumber(i)));
  } else {
    headings=[target<20?'MIDI FX':'Audio FX','','','','Edit'];
    (target<20?midiFx:audioFx).forEach((fx,i)=>pad(i,fx,target<20?'violet':'rose',part().inserts[target-16]===i));
    pad(32,'Clear','rose');pad(39,'Back');
  }
}
function patchLayout(type){
  const midi=type==='midi';
  const {from,to}=patch[type];
  const automatic=midi&&from===0&&rack.follow;
  const route=automatic?null:cable(type,from,to);
  headings=midi?['MIDI in','Slots 1–8','Slots 9–16','Thru out','Route FX']:['Slots 1–8','Slots 9–16','Thru in','Audio out','Route FX'];
  range(midi?8:23).forEach(i=>{
    const name=sourceName(type,i).replace('Slot ','').replace(' in','');
    const count=midi&&i===0&&rack.follow?1:rack[type].filter(r=>r.from===i).length;
    pad(i,name,i<16?'blue':'mint',i===from,count?count+' link'+(count===1?'':'s'):'');
  });
  range(midi?24:7).forEach(i=>{
    const connected=automatic?i===slot:!!cable(type,from,i);
    pad((midi?8:24)+i,targetName(type,i).replace('Slot ',''),midi&&i>=16?'rose':'mint',
      connected,connected?'Linked':'', 'ready',i===to);
  });
  (midi?midiFx:audioFx).forEach((name,i)=>{
    const index=route?.fx.indexOf(i)??-1;
    pad(i+32,name,midi?'violet':'rose',index>=0,index<0?'':'#'+(index+1),route?'ready':'dim');
  });
}
function fileLayout(){
  headings=library?[...exampleRows,'Banks']:['Load rack','Save rack','Load song','Save song','Banks'];
  range(32).forEach(i=>{
    if(library){
      const row=i>>3, index=i%8;
      pad(i,examples[index].name,['mint','violet','amber','blue'][row],
        pending?.index===index&&pending.row===row,exampleRows[row]);
      return;
    }
    const kind=i<16?'rack':'song', save=Boolean(i&8), index=i%8;
    const exists=!!read(dataKey+kind+index);
    pad(i,padNumber(index),kind==='rack'?'mint':'blue',!!(pending?.type===kind&&pending.index===index&&pending.save===save),
      exists?'Saved':save?'New':'',!sd?'dim':exists||save?'ready':'empty');
  });
  banks.forEach((name,i)=>pad(i+32,name,'amber',bank===i,'',sd||i===0?'ready':'dim'));
  pad(35,library?'My files':'Sets','blue',false,library?'Back':'Open');
  pad(38,'Back','gray');pad(39,'Apply','mint',!!pending);
}
function padMap(){
  pads=Array(40).fill(null);headings=[];
  if(studio.active){studio.layout();return}
  if(picker){
    headings=['Pages','','','',''];
    pages.slice(0,6).forEach((name,i)=>pad(i,name,pageColors[i],page===i));
  }else [playLayout,assignLayout,steps.layout,()=>patchLayout('midi'),()=>patchLayout('audio'),fileLayout][page]();
}
function light(i,isHead=false){
  const p=pads[i], off=!p||p.state==='empty';
  const velocity=isHead?3:off?0:p.colour??colors[p.tone];
  const level=isHead?6:off?0:p.brightness??(p.state==='dim'?0:p.lit?6:p.focused?4:p.state==='idle'?0:1);
  apc.receive(1,[p?.pulse?0x99:0x90+level,ledOrder(i),velocity]);
}
function drawPads(){
  padMap();
  const grid=$('grid');
  grid.classList.toggle('labelled',!picker && (page>=3 || page===1&&target>=0));
  if(!grid.children.length) {
    grid.innerHTML=range(5).map(r=>'<div class="row"><span class="caption"></span>'+
      range(8).map(i=>'<button class="pad" data-pad="'+(r*8+i)+'"></button>').join('')+'</div>').join('');
  }
  grid.querySelectorAll('.caption').forEach((el,i)=>el.textContent=headings[i]);
  grid.querySelectorAll('button').forEach((el,i)=>{
    const p=pads[i]||{state:'empty',tone:'gray',name:'',detail:''};
    el.disabled=!pads[i];
    el.className='pad '+p.tone+' '+p.state+(p.focused?' selected':'')+
      (p.current?' current':'')+(p.pulse?' pulse':'')+(p.column?' column':'')+(p.name.length>=7?' long':'');
    el.setAttribute('aria-pressed',!!p.lit);
    const label=p.description||[headings[Math.floor(i/8)],p.name,p.detail].filter(Boolean).join(' ');
    el.setAttribute('aria-label',label);
    el.title=label;
    const html='<b>'+escapeRack(p.name)+'</b>'+(p.detail?'<small>'+escapeRack(p.detail)+'</small>':'');
    if(el.innerHTML!==html) el.innerHTML=html;
    light(i,p.current);
    const led=apc.led(ledOrder(i));
    if(p.colour&&led&&!p.current){
      el.style.setProperty('--c',led.color);
      el.style.setProperty('--power',Math.max(28,led.brightness)+'%');
    }else{
      el.style.removeProperty('--c');el.style.removeProperty('--power');
    }
    el.classList.toggle('ink',captions.paintPad(i,p,label));
  });
  captions.controls();
}
function toolbox(){
  if(studio.active){studio.toolbox();return}
  const type=page===3?'midi':'audio';
  const labels=[
    'Slot '+padNumber(slot),
    target<0?'Choose a pad':(target<16?'Layer '+padNumber(target):'Insert '+padNumber(target-16)),
    'Steps · '+padNumber(slot), 'MIDI patch','Audio patch','Files'
  ];
  let tools='',context='',actions='';
  if(picker) context='Choose a page with the top row. Press Shift again to return.';
  else if(page<=2){
    tools=btn('first','1–8',half===0)+btn('second','9–16',half===1);
    if(page===0){
      tools=btn('layoutA','A',!panelB.active,'aria-label="Interface A"')+
        btn('layoutB','B',panelB.active,'aria-label="Interface B"')+tools;
      actions='<div class="legend"><span class="mint">Layer</span><span class="amber">Notes</span><span class="violet">MIDI FX</span><span class="rose">Audio FX</span></div>';
      context='Combine sounds and MIDI outputs. Row four sets the note limit.';
      if(panelB.active){
        context=$('feedback').classList.contains('warning')?$('feedback').textContent:panelB.hint();
        actions=panelB.summary();
      }
    }else if(page===1){
      context=target<0?'Choose a layer or insert to replace in slot '+padNumber(slot)+'.':'Choose a replacement from '+(target<16?banks[bank]:'the effects library')+'.';
      if(target>=0){
        tools=btn('clear','Clear pad')+btn('back','Back');
        actions=btn('files','Change bank');
      }else actions=btn('return','Return to Play');
    }else{
      tools=btn('overview','Overview',!steps.detail)+btn('detail','32 steps',steps.detail)+tools;
      context=steps.detail?'Choose a slot above. Read left to right. Tap to write or clear.':'One slot per column. Four steps run down. Choose a beat below when stopped.';
      actions=btn('minus','−')+'<b>'+pitch(note)+'</b>'+btn('plus','+')+btn('record','● Record',recording)+btn('clearSteps','Clear pattern');
    }
  }else if(page<=4){
    const {from,to}=patch[type];
    const auto=type==='midi'&&from===0&&rack.follow;
    const route=cable(type,from,to);
    if(type==='midi'&&from===0) tools=btn('follow',auto?'Follow on':'Follow off',auto);
    context=auto?'APC keys follow your slot. Switch Follow off to patch the keys manually.':'Select a source, choose a destination, then connect. Lit destinations are linked.';
    actions='<b>'+sourceName(type,from)+' → '+targetName(type,auto?slot:to)+'</b>'+
      (auto?'':btn('link',route?'Disconnect':'Connect',!!route))+btn('test','Test input');
  }else{
    tools=btn('library',library?'My files':'Examples',library)+btn('sd',sd?'SD inserted':'SD absent',sd);
    context=library?'Choose a full set, a rack or just a song. Confirm to load.':'Confirm to save or load. Tap Flash or SD to switch banks immediately.';
    actions='<b>'+pendingLabel()+'</b>'+btn('cancel','Cancel')+btn('apply','Confirm',!!pending,pending?'':'disabled');
  }
  $('toolbar').innerHTML='<h2>'+(picker?'Page selector':labels[page])+'</h2><div>'+tools+'</div>';
  $('context').textContent=context;
  $('strip').hidden=page!==2||picker||steps.detail;
  if(!$('strip').hidden) $('strip').innerHTML=range(8).map(i=>{
    const tr=half*8+i, s=rack.slots[tr];
    const id=s.enabled.map(j=>s.layers[j]).find(available);
    return btn('slot'+i,'<b>'+padNumber(tr)+'</b> '+(voices[id]||'Silent'),tr===slot);
  }).join('');
  $('actions').innerHTML=actions;
}
function tags(list,tone){
  return list.length?list.map(n=>'<span class="token '+tone+'">'+n+'</span>').join('<i> → </i>'):'<span class="muted">Bypass</span>';
}
function branch(title,content){
  return '<div class="branch"><h3>'+title+'</h3><div>'+content+'</div></div>';
}
function signal(){
  const s=part();
  const on=s.enabled.map(i=>s.layers[i]).filter(available);
  const localVoices=on.filter(id=>!isMidi(id)), external=on.filter(isMidi).map(id=>voices[id]);
  const current=plan.parts[slot];
  for(const send of plan.inputs.get(local(slot))||[]) external.push(send.sink.label);
  const audioIns=rack.audio.filter(r=>r.to===local(slot)).map(r=>sourceName('audio',r.from));
  const outputs=rack.audio.filter(r=>r.from===slot).map(r=>targetName('audio',r.to)+(r.fx.length?' + FX':''));
  const ins=rack.midi.filter(r=>r.to===slot&&!(rack.follow&&r.from===0))
    .map(r=>sourceName('midi',r.from)+(r.fx.length?' + FX':''));
  if(rack.follow) ins.unshift('APC');
  if(current.sequence&&pattern().some(c=>c.length)) ins.push('Steps');
  const header='<div class="display"><small>Slot '+padNumber(slot)+' · Local synthesis</small>'+
    '<div class="math"><strong>'+s.limit+'</strong><span>×</span><strong>'+localVoices.length+'</strong><span>=</span><strong id="budget">'+s.limit*localVoices.length+'</strong></div>'+
    '<div class="math desc"><span>Notes</span><span>Layers</span><span>DSP voices</span></div></div>';
  const list=localVoices.map(id=>'<span class="token '+layerColors[family(id)]+'">'+voices[id]+'</span>').join(' ');
  return header+'<div class="readout" id="meter"></div>'+
    '<div class="path">'+branch('MIDI in · '+(ins.join(' + ')||'No input'),tags(current.pre.fx.map(m=>m.label),'violet'))+
    branch('Parallel layers',list||'<span class="muted">No local sound</span>')+
    (external.length?branch('MIDI out',external.map(name=>'<span class="token rose">'+name+'</span>').join(' ')):'')+
    branch('Audio mix'+(audioIns.length?' · '+audioIns.join(' + '):''),tags(current.post.fx.map(m=>m.label),'rose'))+
    branch('Audio out',outputs.join(' · ')||'No output')+'</div>'+
    '<label class="volume">Level <input id="volume" type="range" min="0" max="100" value="'+level()+'"><span id="level">'+level()+'%</span></label>'+
    (external.length?'<div id="monitor"></div>':'');
}
function inspect(){
  if(studio.active){studio.inspect();return}
  let html;
  if(picker) html='<h2>Shift</h2><p>The first six track buttons also open pages directly. Your instrument keeps playing while you browse.</p>';
  else if(page===0) html=signal();
  else if(page===1){
    html='<h2>Slot '+padNumber(slot)+'</h2>'+branch('Library',banks[bank]+' · 40 positions')+
      branch('Editing',target<0?'Select a layer or an insert':target<16?labelLayer(target):labelFx(target-16))+
      branch('Active layers',part().enabled.map(labelLayer).join(' + ')||'None')+
      '<p>Assign a sound to a pad, then switch it on in Play. Each slot keeps its own choices. Choose a bank in Files to browse a different page of 40.</p>'+
      '<p>The last row of the sound library sends notes to external MIDI ports.</p>'+
      '<p>The built-in sounds use synthesis. Play your own SoundFonts, Decent Sampler presets and Circuit Packs in the '+
      '<a style="color:var(--mint);text-decoration:underline" href="'+(location.protocol==='file:'?'https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/':'native/')+'#sampler">sampler</a>.</p>'+btn('return','Play slot '+padNumber(slot));
  }else if(page===2){
    html=steps.inspector();
  }else if(page<5){
    const type=page===3?'midi':'audio', p=patch[type];
    const auto=type==='midi'&&p.from===0&&rack.follow;
    const route=auto?null:cable(type,p.from,p.to);
    const cables=auto?[{to:slot}]:rack[type].filter(r=>r.from===p.from);
    html='<h2>'+sourceName(type,p.from)+'</h2>'+branch('Destinations',cables.map(r=>targetName(type,r.to)).join(' · ')||'None')+
      branch('Selected cable',auto?'Follow · Slot '+padNumber(slot):targetName(type,p.to)+(route?' · connected':' · open'))+
      branch('Effects in order',route?tags(route.fx.map(i=>(page===3?midiFx:audioFx)[i]),page===3?'violet':'rose'):'Choose a fixed cable')+
      (route?btn('reverse','Reverse')+btn('clearChain','Clear FX'):'')+
      '<p>'+(page===3?'Route an input directly to a MIDI out for Thru. Use a slot for its instruments. DIN represents an adapter.':'Patch an input to an output for Thru. Test input injects a tone just before the route effects. Outputs share a stereo monitor.')+'</p>'+
      (page===3?'<h3>MIDI out</h3><div id="monitor"></div>':'');
  }else{
    const piece=examples[exampleIndex];
    html=library?
      '<h2>'+piece.name+' · '+piece.bpm+' BPM</h2><p>'+piece.about+'</p>'+
      branch('Slots',piece.parts.map(([n,sounds])=>'<span class="token mint">'+padNumber(n-1)+' '+voices[sounds[0]]+'</span>').join(''))+
      branch('Set A / B','Load the rack and song with the original rhythm or its variation.')+
      branch('Rack / Song','Replace only the selected half. Saved files remain intact.')+btn('steps','Open Steps'):
      '<h2>'+banks[bank]+'</h2>'+branch('Source for Assign','32 sounds + 8 MIDI outputs')+
      '<p>Switching banks stops playback and keeps your rack. Files are stored in this browser.</p>'+
      '<h3>Example sets</h3><div class="examples">'+examples.map((x,i)=>btn('example'+i,x.name)).join('')+'</div>'+
      '<p>Choose an example to explore its two variations, rack or song.</p>';
  }
  $('inspector').innerHTML=html;
}
function meter(){
  midiKeyboard.showRoute();
  if(studio.active){studio.meter();return}
  const list=engine.groups[slot];
  const heldCount=list.length;
  if($('meter')) $('meter').textContent=page===2?
    (head<0?'Stopped':'Step '+padNumber(head)+' / 32')+' · Beat '+(steps.beat+1)+' · '+pitch(note):
    heldCount+' held'+(heldCount?'  ·  '+list.map(g=>pitch(g.note)).join(' '):'  ·  Play the keys');
  if($('monitor')) $('monitor').innerHTML=monitor();
  $('state').textContent='Slot '+padNumber(slot)+'  ·  '+banks[bank]+'  ·  '+(running?'Step '+padNumber(head):'Stopped');
}
function draw(){
  if(plan.recording!==recording) rebuild();
  if(page===3&&patch.midi.from===0&&rack.follow) patch.midi.to=slot;
  const previous=document.activeElement?.dataset.do;
  $('console').hidden=page===6;
  $('system').hidden=page!==6;
  $('nav').querySelectorAll('button').forEach((el,i)=>el.setAttribute('aria-pressed',i===page));
  $('play').setAttribute('aria-pressed',running);
  $('play').hidden=document.querySelector('.tempo').hidden=studio.active&&!running&&
    ![...studio.plan.nodes.values()].some(n=>n.module==='sequencer');
  $('play').textContent=running?'■  Stop':'▶  Play';
  apc.receive(1,[0x90,91,running?1:0]);
  apc.receive(1,[0x90,93,recording?1:0]);
  range(8).forEach(i=>apc.receive(1,[0x90,i+64,!studio.active&&(i===page||i===6+half)?1:0]));
  if(page!==2||picker) range(5).forEach(i=>apc.receive(1,[0x90,82+i,0]));
  if(page!==6){
    toolbox(); drawPads(); inspect();
    const connected=rack.follow?[slot]:rack.midi.filter(r=>r.from===0&&r.to<16).map(r=>r.to);
    const lights=connected.flatMap(i=>rack.slots[i].enabled.map(j=>rack.slots[i].layers[j]).filter(available).map(id=>lightColors[family(id)]));
    apc.setKeyLights(studio.active?()=>[lightColors[0]]:page===2&&!picker?steps.keyLights:()=>lights);
  }
  meter();
  routeView.paint();
  if(previous) document.querySelector('[data-do="'+previous+'"]')?.focus({preventScroll:true});
}
const actions={
  layoutA:()=>{panelB.active=false},layoutB:()=>{panelB.active=true},
  first:()=>{half=0}, second:()=>{half=1}, clear:()=>assign(null),back:()=>{target=-1},
  files:()=>switchPage(5),return:()=>switchPage(0),
  plus:()=>steps.shiftNote(1),minus:()=>steps.shiftNote(-1),record,clearSteps:steps.clear,
  prev:()=>steps.changePattern(-1),next:()=>steps.changePattern(1),
  overview:()=>steps.selectView(false),detail:()=>steps.selectView(true),
  follow,link:()=>editCable(page===3?'midi':'audio','switch'),test:testInput,
  clearChain:()=>editCable(page===3?'midi':'audio','clear'),reverse:()=>editCable(page===3?'midi':'audio','reverse'),
  library:toggleLibrary,sd:changeSD,cancel:()=>{pending=null},apply:confirmFile
};
examples.forEach((_,i)=>actions['example'+i]=()=>{library=true; selectFile(i)});
actions.steps=()=>switchPage(2);
range(8).forEach(i=>actions['slot'+i]=()=>choose(half*8+i));
patternNames.forEach((_,i)=>actions['pattern'+i]=()=>steps.changePattern(i-song.selected[slot]));
for(const command of ['Copy','Paste','Clear']) actions[command]=()=>steps.arm(command);
$('nav').innerHTML=pages.map((name,i)=>'<button data-page="'+i+'"><small>'+padNumber(i)+'</small>'+name+'</button>').join('')+
  '<button id="graphToggle" aria-controls="routing" aria-pressed="false">Graph</button>';
const routeView=initRouteView();
const studio=initRackEditor();
$('openPlanner').onclick=()=>{
  studio.open('');
  if(studio.active) studio.showPlan('budgets');
};
// Capture the original beat and slot before the playhead moves. Keep the
// button itself alive while dynamic cell contents and LED feedback change.
const stepPointers=new Map();
$('grid').addEventListener('pointerdown',e=>{
  const button=e.target.closest('[data-pad]');
  if(!button||page!==2||picker||e.button!==0||!steps.isCell(+button.dataset.pad)) return;
  e.preventDefault();
  button.setPointerCapture(e.pointerId);
  stepPointers.set(e.pointerId,+button.dataset.pad);
  steps.down(+button.dataset.pad);
});
for(const event of ['pointerup','pointercancel','lostpointercapture']){
  $('grid').addEventListener(event,e=>{
    if(!stepPointers.has(e.pointerId)) return;
    const i=stepPointers.get(e.pointerId);
    stepPointers.delete(e.pointerId);
    steps.up(i,event!=='pointerup');
  });
}
document.addEventListener('click',e=>{
  const button=e.target.closest('button');
  if(!button) return;
  if(button.hasAttribute('data-pad')){
    const i=+button.dataset.pad;
    if(page===2&&!picker&&steps.isCell(i)&&(e.detail||e.pointerType)) return;
    padAction(i);
  }
  if(button.hasAttribute('data-page')) switchPage(+button.dataset.page);
  if(button.dataset.do){actions[button.dataset.do]();draw()}
});
$('guide').onclick=()=>$('help').showModal();
$('play').onclick=transport;
$('tempo').onchange=e=>{song.tempo=clamp(Math.round(Number(e.target.value)||108),45,200);e.target.value=song.tempo};
$('panic').onclick=stopAll;
$('sound').onclick=()=>setSound(!engine.sounding());
$('chord').onclick=toggleChord;
$('inspector').addEventListener('change',e=>{
  if(e.target.id==='brightness') steps.setBrightness(+e.target.value);
  if(e.target.id==='strike'){
    apc.velocity=clamp(Math.round(+e.target.value||96),1,127);
    e.target.value=apc.velocity;
  }
});
$('inspector').addEventListener('input',e=>{
  if(e.target.id!=='volume') return;
  part().volume=Number(e.target.value)/100;
  engine.update(slot); $('level').textContent=level()+'%'; captions.controls(); routeView.paint();
});
function toggleSurface(){
  const guided=apc.toggleAttribute('guided');
  $('console').classList.toggle('physical',!guided);
  $('view').textContent=guided?'APC view':'Grid view';
  $('view').setAttribute('aria-pressed',!guided);
}
$('view').onclick=toggleSurface;
apc.addEventListener('midioutput',e=>{
  const {cable,bytes}=e.detail;
  if(cable===0) apcKeys.receive(...bytes); else panelEvent(...bytes);
});
function wake(){
  if(!restored) {
    restored=true;
    if(read('minimidi.sound')==='on') setSound(true,false);
  }
  engine.wake();
}
window.addEventListener('pointerdown',wake,true);
window.addEventListener('keydown',wake,true);
window.addEventListener('storage',e=>{
  if(e.key!=='minimidi.sound') return;
  if(restored || e.newValue!=='on') setSound(e.newValue==='on',false);
  else {
    $('sound').textContent='Mute sound';
    $('sound').setAttribute('aria-pressed',true);
  }
});
for(const event of ['keydown','keyup']) window.addEventListener(event,e=>{
  if(e.code==='Escape'&&!$('help').open){if(event==='keydown') stopAll();return}
  if(event==='keydown'&&e.target.closest?.('#rackEditor,#rackBar,.rack-fields')) return;
  if(e.target===apc || (event==='keydown' && (['INPUT','SELECT'].includes(e.target.tagName)&&e.target.type!=='checkbox'||$('help').open))) return;
  if(/^(Key[A-Z]|Digit[0-9]|BracketLeft|BracketRight|ShiftLeft|ShiftRight)$/.test(e.code))
    apc.dispatchEvent(new KeyboardEvent(event,{code:e.code,key:e.key,repeat:e.repeat,ctrlKey:e.ctrlKey,metaKey:e.metaKey,altKey:e.altKey}));
});
window.addEventListener('pagehide',stopAll);
document.addEventListener('visibilitychange',()=>{if(document.hidden) stopAll()});
if(read('minimidi.sound')==='on'){
  $('sound').textContent='Mute sound';
  $('sound').setAttribute('aria-pressed',true);
}

// Shared links open a view. They never load a file, change the label
// preference, enable audio or start the transport.
const opening=new URLSearchParams(location.search);
const startupExample=examples.findIndex(piece=>piece.name.toLowerCase()===opening.get('example')?.toLowerCase());
if(startupExample>=0){
  const fresh=makeExample(startupExample);
  rack=fresh.rack;song=fresh.song;
  exampleIndex=startupExample;
  $('tempo').value=song.tempo;
  rebuild();
}
panelB.active=opening.get('layout')==='b';
if(opening.get('graph')==='1') routeView.show();
if(opening.get('fit')==='1') $('fitFlow').click();
if(opening.get('view')==='apc') toggleSurface();
if(opening.get('page')==='steps') page=2;
if(opening.get('page')==='examples'){page=5;library=true}
draw();
const planView=opening.get('plan')||(location.pathname.endsWith('/planner.html')?'budgets':'');
const startRack=opening.get('studio')||(planView?'split':'');
if(startRack==='empty'){
  const rack=RackModel.blank(),id=opening.get('add');
  if(Object.hasOwn(RackModel.types,id)) RackModel.add(rack,id);
  studio.open('',rack,false);
}
if(startRack==='split') studio.open('',RackModel.example());
if(startRack==='current') studio.open('');
if(startRack==='tdm') studio.open('',BlockPlan.distributed());
if(startRack==='panels'){studio.open('',RackModel.panels(),false);if(!planView) studio.showLive()}
if(studio.active&&planView) studio.showPlan(planView,opening.get('graph')==='1');
