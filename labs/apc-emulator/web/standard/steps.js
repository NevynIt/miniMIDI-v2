'use strict';
// APC Live, performance/controls.hpp: visibleBeat, stepTarget, heldTarget,
// stepLevel and pitch colours. The Standard study uses two banks of 8 parts
// and sends notes to its layered slot engine rather than the Live synths.
const steps=(()=>{
  let detail=false, beat=0, brightness=0, editing='', confirm='', copy=null;
  let hold=null, shift=false, shifted=false, hitIndex=-1, colourTimer=null;
  const keys=new Map();
  const last=range(16).map(()=>({n:60,v:96}));
  const hue=[5,9,13,17,21,33,37,41,45,49,53,57];
  const pitchColours=['#ff6161','#ff8939','#ffff60','#a4ff4a','#6cff77','#50fbd1','#68cbfa','#719cff','#8380ff','#b98aff','#f276ff','#ff609c'];
  const partPalette=[5,9,21,49,37,53,13,29];
  const kitNames=['Kick','Snare','Hat','Tom'];
  const kit=i=>i===9||rack.slots[i].enabled.some(j=>isKit(rack.slots[i].layers[j]));
  const label=(track,n)=>kit(track)?kitNames[n%4]:pitch(n);
  const channelColour=(track,n)=>kit(track)?[5,41,13,49][n%4]:hue[n%12];
  const visibleBeat=()=>running?Math.max(0,head)>>2:beat;
  const isCell=i=>detail?i>=8:i<32;
  const targetAt=i=>{
    const track=detail?slot:half*8+i%8;
    const pos=detail?i-8:visibleBeat()*4+Math.floor(i/8);
    return {i,track,pos,row:pattern(track)};
  };
  const cellIsHeld=t=>hold&&hold.row===t.row&&hold.pos===t.pos;
  function preview(t,one=-1){
    const hits=t.row[t.pos];
    for(const [j,h] of hits.entries()){
      if(one!==-1&&one!==j) continue;
      const key='preview'+serial++;
      engine.press(key,h.n,h.v,0,t.track);
      setTimeout(()=>engine.release(key),250);
    }
    describe(t);
  }
  function describe(t){
    notice('Slot '+padNumber(t.track)+' · Step '+padNumber(t.pos)+' · '+
      (t.row[t.pos].map(h=>label(t.track,h.n)+' v'+h.v).join(' + ')||'Empty'));
  }
  function assignNote(t,hit,overdub=false){
    const hits=t.row[t.pos];
    if(!kit(t.track)) t.row[t.pos]=[hit];
    else{
      const k=hits.findIndex(h=>h.n===hit.n);
      if(k>=0){
        if(overdub) hits[k]=hit;
        else hits.splice(k,1);
      }else if(hits.length<4) hits.push(hit);
      else {notice('Four hits already. Repeat a pitch to remove it.');return}
    }
    describe(t);
  }
  function keyDown(n,v,key){
    const track=hold?.track??slot;
    const h={n,v};
    last[track]=h;
    if(hold){
      hold.used=true; assignNote(hold,h);
    }else if(recording&&running){
      assignNote({track,row:pattern(track),pos:head},h,true);
    }else keys.set(key,h);
    return track;
  }
  function keyUp(key){ keys.delete(key) }
  function releaseTrack(i){
    for(let j=0;j<4;j++) engine.release('step'+i+'-'+j);
  }
  function tick(){
    for(let i=0;i<16;i++){
      releaseTrack(i);
      if(plan.parts[i].sequence)
        pattern(i)[head].forEach(({n,v},j)=>engine.press('step'+i+'-'+j,n,v,0,i));
    }
    if(page===2&&!picker) drawPads();
  }
  function arm(action){
    if(action==='Paste'&&!copy){notice('Copy a step first.');return}
    editing=action===editing?'':action; confirm='';
    notice(editing?editing+' · Choose a step.':'');
  }
  function edit(t){
    const token=[t.track,song.selected[t.track],t.pos].join('/');
    if(editing==='Copy') copy=t.row[t.pos].map(h=>({...h}));
    else if(token!==confirm){confirm=token;notice('Tap step '+padNumber(t.pos)+' again to '+editing.toLowerCase()+'.');return}
    else t.row[t.pos]=editing==='Clear'?[]:copy.slice(0,kit(t.track)?4:1).map(h=>({...h}));
    notice(editing+' · Step '+padNumber(t.pos)); editing=confirm='';
  }
  function down(i){
    if(!isCell(i)){
      if(detail) choose(half*8+i);
      else{
        beat=i-32;
        notice(running?'Playback follows the current beat. Stop to browse.':'Beat '+(beat+1));
      }
      draw();return;
    }
    if(hold) return;
    const t=targetAt(i);
    if(shift){ shifted=true;preview(t);return }
    if(slot!==t.track) choose(t.track);
    if(editing) edit(t);
    else if(keys.size) assignNote(t,[...keys.values()].at(-1));
    else{
      hold={...t,start:performance.now(),used:false};describe(hold);
    }
    draw();
  }
  function up(i,cancel=false){
    if(hold?.i!==i) return;
    const t=hold;
    hold=null;hitIndex=-1;
    if(!cancel&&!t.used&&performance.now()-t.start<500){
      if(t.row[t.pos].length) t.row[t.pos]=[];
      else t.row[t.pos]=[{...last[t.track]}];
      describe(t);
    }
    draw();
  }
  function cancel(){
    hold=null;hitIndex=-1;keys.clear();editing=confirm='';shift=shifted=false;
    clearTimeout(colourTimer);
  }
  function changePattern(d){
    const p=(song.selected[slot]+patternNames.length+d)%patternNames.length;
    song.selected[slot]=p;
    notice('Slot '+padNumber(slot)+' · Pattern '+patternNames[p]);
  }
  function selectView(value){
    detail=value;
    if(hold) hold.used=true;
    notice(detail?'Read left to right, then down.':'One slot per column. Choose a beat below.');
  }
  function shiftKey(on){
    if(on){shift=true;shifted=false}
    else if(shift){
      if(!shifted){picker=!picker;cancel()}
      shift=false;shifted=false;
    }
    draw();
  }
  function side(r,on){
    if(!on){hitIndex=-1;drawPads();return}
    if(r===4) selectView(!detail);
    else if(hold&&kit(hold.track)){
      hold.used=true;hitIndex=r;preview(hold,r);
    }else if(detail&&r<2) brightness=brightness===r+1?0:r+1;
    else if(!detail) beat=r+Math.floor(beat/4)*4;
    else changePattern(r===2?-1:1);
    draw();
  }
  function scenes(){
    if(hold&&kit(hold.track)) return ['Hit 1','Hit 2','Hit 3','Hit 4','View'];
    if(detail) return ['Octave','Velocity','Pat −','Pat +','Overview'];
    return range(4).map(n=>'Beat '+(1+n+4*Math.floor(visibleBeat()/4))).concat('32 steps');
  }
  function lamps(){
    for(let i=0;i<5;i++){
      const on=hold&&kit(hold.track)?i<hold.row[hold.pos].length:
        detail?i===4||i<2&&brightness===i+1:i===visibleBeat()%4;
      apc.receive(1,[0x90,82+i,Number(on)]);
    }
  }
  function layout(){
    const b=visibleBeat();
    const heldNotes=[...keys.values()].map(h=>h.n);
    headings=detail?['Slot','01 – 08','09 – 16','17 – 24','25 – 32']:
      range(4).map(i=>'Step '+padNumber(4*b+i)).concat('Beat');
    let animate=false;
    for(let i=0;i<40;i++){
      const col=i%8,tr=half*8+col;
      if(!isCell(i)){
        if(detail){
          const s=rack.slots[tr], layer=s.enabled.map(j=>s.layers[j]).find(available);
          const title=voices[layer]||'Silent';
          pad(i,padNumber(tr),'mint',slot===tr,title);
          pads[i].colour=partPalette[col];
        }else{
          pad(i,'Beat '+(col+1),'mint',b===col);
          pads[i].colour=b===col?3:2;
        }
        continue;
      }
      const t=targetAt(i), hits=t.row[t.pos], pressed=cellIsHeld(t);
      const filter=keys.size>0&&t.track===slot;
      const exact=hits.filter(h=>heldNotes.includes(h.n));
      const related=hits.filter(h=>heldNotes.some(n=>kit(t.track)?n%4===h.n%4:n%12===h.n%12));
      const pool=filter&&exact.length?exact:filter&&related.length?related:hits;
      if(pool.length>1) animate=true;
      const h=pressed&&hits[hitIndex]?hits[hitIndex]:pool.length?pool[Math.floor(performance.now()/400)%pool.length]:null;
      const name=h?label(t.track,h.n):'';
      const velocity=h?'v'+h.v:'';
      const index=padNumber(t.pos);
      pad(i,detail?(name||index):index,'blue',!!h,detail&&h?index+' '+velocity:name,h?'ready':'idle',pressed);
      const p=pads[i];
      p.caption=detail&&h?index+' '+name+'\n'+velocity:detail?index:index+(name?'\n'+name:'');
      p.description='Slot '+padNumber(t.track)+' · Step '+index+' · '+(h?name+' '+velocity:'Empty');
      p.column=!detail&&t.track===slot;
      p.current=running&&head===t.pos&&!pressed&&!filter&&(detail||t.row.some(c=>c.length));
      p.colour=h?(detail||pressed||filter||kit(t.track)?channelColour(t.track,h.n):partPalette[col]):pressed?3:0;
      if(h){
        const level=brightness===2?Math.floor((h.v-1)/18):brightness===1&&!kit(t.track)?
          [0,1,2,4,6][clamp(Math.floor(h.n/12)-3,0,4)]:6;
        p.brightness=filter?(exact.length||related.length?6:0):clamp(level,0,6);
        p.pulse=filter&&!exact.length&&!!related.length;
      }
    }
    clearTimeout(colourTimer);
    if(animate&&!running) colourTimer=setTimeout(()=>{if(page===2&&!picker) drawPads()},401);
    lamps();
  }
  function keyLights(n){ return [pitchColours[hue.indexOf(channelColour(slot,n))]] }
  function inspector(){
    const current=song.selected[slot], count=pattern().reduce((n,c)=>n+c.length,0);
    return '<h2>Slot '+padNumber(slot)+' · Pattern '+patternNames[current]+'</h2>'+
      '<div id="meter" class="readout"></div>'+
      '<div class="patterns">'+patternNames.map((name,i)=>btn('pattern'+i,name,current===i)).join('')+'</div>'+
      branch('Pattern · '+count+' notes',btn('prev','◀ Pattern')+btn('next','Pattern ▶'))+
      '<label class="step-option">Step brightness<select id="brightness">'+
      ['Uniform','Octave','Velocity'].map((name,i)=>'<option value="'+i+'" '+(brightness===i?'selected':'')+'>'+name+'</option>').join('')+'</select></label>'+
      '<label class="step-option">Virtual key velocity<input type="number" id="strike" min="1" max="127" value="'+apc.velocity+'"></label>'+
      '<div class="step-edit">'+['Copy','Paste','Clear'].map(f=>btn(f,f,editing===f)).join('')+'</div>'+
      '<p>Hold a key to find its notes. Shift + step previews without editing. Hold a step and play a key, or hold the key first.</p>'+
      '<p>Each slot has five patterns. The bottom side button changes views. Use Shift and ◀ or ▶ for patterns.</p>';
  }
  return {
    layout,inspector,keyLights,scenes,isCell,down,up,cancel,tick,keyDown,keyUp,shiftKey,side,changePattern,arm,selectView,releaseTrack,
    pitchFor(i){return last[i].n},
    shiftNote(d){note=clamp(note+d,0,127); last[slot]={n:note,v:apc.velocity}},
    recordNote(n,v,track=slot){assignNote({track,row:pattern(track),pos:head},{n,v},true)},
    reset(){cancel();beat=0;last.forEach(h=>{h.n=60;h.v=96})},
    setBrightness(value){brightness=value;drawPads()},
    shiftPattern(d){shifted=true;changePattern(d);draw()},
    clear(){pattern().forEach(c=>c.length=0);releaseTrack(slot)},
    stop(){range(16).forEach(releaseTrack)},
    get shift(){return shift},get detail(){return detail},get beat(){return visibleBeat()}
  };
})();
