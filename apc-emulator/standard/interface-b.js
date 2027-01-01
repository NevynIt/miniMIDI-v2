'use strict';
// A and B share the slot, the assignments and every cable. Only navigation
// (function, focused insert, selected endpoint and TDM page) is local to B.
const panelB=(()=>{
  const names=['MIDI in','MIDI out','MIDI FX','Audio in','Audio out','Audio FX','Voices','TDM'];
  const tones=['violet','violet','violet','mint','mint','mint','amber','blue'];
  const selected=[0,0,0,0,0,4];
  let mode=1, direction=0, bankStart=1, channel=1;
  const laneNames=['MIDI TX','MIDI RX','Audio TX','Audio RX'];
  const type=()=>mode<3?'midi':'audio';
  const insert=()=>selected[mode];
  const editFx=()=>mode===2||mode===5;
  function route(){
    const n=selected[mode];
    if(mode===0) return {from:n,to:slot};
    if(n===7) return {from:slot,to:local(slot)};
    return mode===3?{from:n+16,to:local(slot)}:{from:slot,to:n};
  }
  function busRoute(n){
    const type=direction<2?'midi':'audio',write=direction%2===0;
    const address=busAddress(type,n,write);
    const from=write?(type==='midi'?local(slot):slot):address;
    const to=write?address:(type==='midi'?slot:local(slot));
    return {type,from,to};
  }
  function title(r,kind=type()){
    return sourceName(kind,r.from)+' → '+targetName(kind,r.to);
  }
  function hint(){
    return [
      'Choose a source, then Link. Set cable effects in the order you want to hear them.',
      'Switch generators and MIDI destinations independently. Held notes follow the layer switches.',
      'Toggle an insert or select Edit. Pick a preset below, move it or adjust its pitch.',
      'Feed the mix before its inserts. Return sends the processed mix back through a delay.',
      'Select an output, then Link. Each cable has its own effect order.',
      'Toggle an insert or select Edit. Pick a preset below, move it or adjust filter cutoff.',
      'Toggle the same 16 layers as A. The note limit applies to the whole chord.',
      'Choose signal and direction, then tap a channel. One writer, any number of readers.'
    ][mode];
  }
  function summary(){
    let text='';
    if(editFx()){
      const i=insert(),s=part();
      text='Insert '+(i%4+1)+' · '+insertName(s,i)+(s.active.includes(i)?' · On':' · Bypassed');
    }else if(mode===1||mode===6){
      text=part().enabled.length+' layers · '+part().limit+' notes';
    }else if(mode===7){
      const ch=plan.channels.get(channel);
      text=busLabel(channel)+' · '+(ch?ch.type.toUpperCase()+' · '+(ch.writer===null?'No writer':sourceName(ch.type,ch.writer))+
        ' → '+(ch.readers.map(k=>targetName(ch.type,k)).join(', ')||'No readers'):'Free');
    }else text=title(route());
    return '<b>'+names[mode]+'</b><span>'+text+'</span>';
  }
  function fxLayout(){
    const s=part(),audio=mode===5,index=insert(),offset=audio?4:0;
    headings=['Slot','Chain / edit','Assign','Adjust','Function'];
    range(4).forEach(n=>{
      insertTile(8+n,n+offset);
      pads[8+n].focused=index===n+offset;
      pad(12+n,'Edit '+(n+1),'blue',index===n+offset);
    });
    (audio?audioFx:midiFx).forEach((name,n)=>pad(16+n,name,tones[mode],s.inserts[index]===n));
    pad(24,'←','gray',false,'Move',index>offset?'ready':'dim');
    pad(25,'→','gray',false,'Move',index<offset+3?'ready':'dim');
    pad(26,'Clear','rose');
    pad(27,'Reset','gray');
    const adjustable=['transpose','biquad'].includes(effectKind(audio,s.inserts[index]));
    (audio?['−1k','−100','+100','+1k']:['−12','−1','+1','+12']).forEach((v,n)=>
      pad(28+n,v,'amber',false,audio?'Hz':'Semi',adjustable?'ready':'dim'));
  }
  function changeFx(i){
    const s=part(),audio=mode===5;
    if(i<16){
      const j=i%4+(audio?4:0);
      selected[mode]=j;
      if(i<12) setFx(j);
      return;
    }
    const j=insert(), id=s.inserts[j];
    if(i<24||i===26){target=16+j;assign(i===26?null:i-16);return}
    const values=s.values??=Array(8).fill(null);
    if(i<26){
      const dest=j+(i===24?-1:1);
      if(dest<0||dest>7||Math.floor(dest/4)!==Math.floor(j/4)) return;
      for(const field of [s.inserts,values]) [field[dest],field[j]]=[field[j],field[dest]];
      s.active=s.active.map(n=>n===dest?j:n===j?dest:n);
      selected[mode]=dest;
    }else if(i===27) values[j]=null;
    else if(effectKind(audio,id)==='transpose')
      values[j]=clamp((values[j]??shiftValues[id])+[-12,-1,1,12][i-28],-24,24);
    else if(effectKind(audio,id)==='biquad')
      values[j]=clamp((values[j]??(id===5?480:id===4?1100:1600))+[-1000,-100,100,1000][i-28],100,8000);
    else {notice('Choose a transpose or filter preset first.');return}
    engine.update(slot,audio);
  }
  function wireLayout(){
    const midi=mode===0,r=route(),wire=cable(type(),r.from,r.to);
    const auto=midi&&r.from===0&&rack.follow;
    headings=['Slot',names[mode],'Cable FX','Actions','Function'];
    range(8).forEach(n=>{
      const from=mode===4?slot:midi?n:n===7?slot:16+n;
      const to=midi?slot:mode===4&&n!==7?n:local(slot);
      const linked=midi&&n===0&&rack.follow||!!cable(type(),from,to);
      pad(8+n,midi?midiSources[n]:buses[n]||'Return',tones[mode],linked,
        linked?'Linked':'','ready',n===selected[mode]);
    });
    (midi?midiFx:audioFx).forEach((fx,n)=>{
      const pos=auto?-1:wire?.fx.indexOf(n)??-1;
      pad(16+n,fx,midi?'violet':'rose',pos>=0,pos<0?'':'#'+(pos+1),wire&&!auto?'ready':'dim');
    });
    pad(24,auto?'Follow':wire?'Unlink':'Link','mint',!!wire||auto);
    pad(25,'Test','blue');
    pad(26,'Reverse','amber',false,'',wire&&!auto?'ready':'dim');
    pad(27,'Clear','rose',false,'FX',wire&&!auto?'ready':'dim');
    if(midi){
      pad(28,'Follow','violet',rack.follow,'APC');
      pad(29,'Steps','amber',part().sequence!==false,'Source');
    }
    pad(30,'TDM','blue',false,mode===4?'TX':'RX');
    pad(31,'Graph','blue',!$('routing').hidden);
  }
  function wirePress(i){
    if(i<16){selected[mode]=i-8;return}
    const r=route();
    if(i<24) editCable(type(),i-16,r);
    else if(i===24) editCable(type(),'switch',r);
    else if(i===25){
      if(mode===0){
        const key='try'+serial++;
        engine.press(key,60,98,r.from);
        setTimeout(()=>{engine.release(key);meter()},480);
      }else engine.ping(r.from);
    }else if(i===26||i===27) editCable(type(),i===26?'reverse':'clear',r);
    else if(mode===0&&i===28) follow();
    else if(mode===0&&i===29){
      part().sequence=part().sequence===false;
      if(!part().sequence) steps.releaseTrack(slot);
      rebuild();
    }else if(i===30){direction=mode===0?1:mode===3?3:2; mode=7}
    else if(i===31) routeView.toggle();
  }
  function busLayout(){
    headings=['Slot','Direction',bankStart+' – '+(bankStart+7),(bankStart+8)+' – '+(bankStart+15),'Function'];
    laneNames.forEach((name,j)=>pad(8+j,name.split(' ')[0],j<2?'violet':'mint',direction===j,j%2?'RX':'TX'));
    pad(12,'1–16','blue',bankStart===1);
    pad(13,'17–32','blue',bankStart===17);
    pad(14,'Graph','blue',!$('routing').hidden);
    pad(15,'All','gray',false,'Routes');
    range(16).forEach(j=>{
      const n=j+bankStart, {type,from,to}=busRoute(n),ch=plan.channels.get(n);
      const taken=ch&&(ch.type!==type||(direction%2===0&&ch.writer!==null&&ch.writer!==from));
      pad(16+j,String(n).padStart(2,'0'),ch?ch.type==='midi'?'violet':'mint':'blue',
        !!cable(type,from,to),ch?ch.type==='midi'?'MIDI':'Audio':'Free',taken?'dim':'ready',n===channel);
    });
  }
  function busPress(i){
    if(i<12) direction=i-8;
    else if(i<14){bankStart=i===12?1:17;channel=bankStart}
    else if(i===14) routeView.toggle();
    else if(i===15) routeView.all();
    else {
      channel=bankStart+i-16;
      const link=busRoute(channel);
      editCable(link.type,'switch',link);
    }
  }
  function layout(){
    const s=part();
    if(mode===1||mode===6){
      headings=['Slot','Layers 1–8','Layers 9–16',mode===1?'MIDI out':'Polyphony','Function'];
      range(16).forEach(i=>layerTile(8+i,i,false));
      range(8).forEach(i=>{
        const position=s.layers.indexOf(64+i);
        if(mode===6) pad(24+i,String(i+1),'amber',i<s.limit,'','ready',i+1===s.limit);
        else pad(24+i,ports[i],'rose',position>=0?s.enabled.includes(position):!!cable('midi',local(slot),i+16));
      });
    }else if(editFx()) fxLayout();
    else if(mode===7) busLayout();
    else wireLayout();
    names.forEach((name,i)=>{
      const [title,subtitle]=name.split(' ');
      pad(32+i,title,tones[i],mode===i,subtitle||'');
      pads[32+i].description=names[i]+' · Choose function';
    });
  }
  function press(i){
    notice('');
    if(i>=32){mode=i-32;return}
    if(editFx()) changeFx(i);
    else if(mode===7) busPress(i);
    else if(mode===1||mode===6){
      if(i<24) setLayer(i-8);
      else if(mode===6){part().limit=i-23;engine.update(slot)}
      else{
        const layer=part().layers.indexOf(i-24+64);
        if(layer>=0) setLayer(layer);
        else editCable('midi','switch',{from:local(slot),to:i-24+16});
      }
    }else wirePress(i);
  }
  return {active:false,layout,press,hint,summary};
})();
