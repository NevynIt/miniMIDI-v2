'use strict';
const escapeRack=value=>String(value).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[c]);
function initRackEditor(){
  const M=RackModel,T=M.types,esc=escapeRack,player=rackPlayer(paintDisplays),bar=$('rackBar'),editor=$('rackEditor');
  const storage='minimidi.graph.v1.';
  const sections=['Design','Live','Pages','Firmware','Files'];
  const past=[],future=[];
  const library=RackLibrary.browser();
  const rackId=globalThis.crypto?.randomUUID?.();
  const channel=rackId&&window.BroadcastChannel?new BroadcastChannel('miniMIDI.rack.v1'):null;
  if(channel) channel.onmessage=({data})=>{
    if(!active||!data||data.target&&data.target!==rackId)return;
    const reply=fields=>channel.postMessage({request:data.request,id:rackId,name:doc.name,...fields});
    if(data.action==='list')reply({action:'rack'});
    if(data.action==='add'&&data.target===rackId&&Object.hasOwn(T,data.module)){
      try{
        use('addType:'+data.module);
        reply({action:'added'});
      }catch(error){reply({action:'failed',error:error.message})}
    }
  };
  let graphInPlanner=false;
  let active=false,doc,compiled,selected='',tab='Design',pageIndex=0,fit=false,learning='',linkStart=null,trace=false;
  let mapping=0,targetId='',addMode=false,chosenType='sound.piano',ccPreview=64,lastCC='';
  const get=id=>M.byId(doc,id),current=()=>doc.pages[pageIndex];
  const planner=initBlockPlanner({
    selected:()=>selected,select:id=>{selected=id},plan:()=>compiled,rack:()=>doc,save:download,revise,remove,
    inventory:firmwareUI,requirements:()=>download(projection(),'-requirements'),
    visible:()=>active&&tab==='Firmware',paint:()=>routeView.paint(true),
    open:r=>{load(r,true);switchTab('Firmware')}
  });
  const idName=id=>M.title(doc,id);
  const pretty=x=>Math.round(x*100)/100;
  const input=(key,title,value,extra='')=>'<label>'+esc(title)+'<input data-field="'+key+'" value="'+esc(value)+'" '+extra+'></label>';
  const num=(key,title,value,min,max,step=1)=>input(key,title,value,'type="number" min="'+min+'" max="'+max+'" step="'+step+'"');
  const opt=(key,title,chosen)=>'<option value="'+esc(key)+'"'+(String(chosen)===String(key)?' selected':'')+'>'+esc(title)+'</option>';
  const select=(key,title,items,chosen)=>'<label>'+esc(title)+'<select data-field="'+key+'">'+items.map(o=>opt(...o,chosen)).join('')+'</select></label>';
  const button=(key,title,on=false,cls='')=>'<button data-rack="'+esc(key)+'" class="'+cls+'"'+(on?' aria-pressed="true"':'')+'>'+esc(title)+'</button>';
  const row=content=>'<div class="rack-row">'+content+'</div>';
  const title=text=>'<h3>'+esc(text)+'</h3>';
  const muted=text=>'<p class="rack-hint">'+esc(text)+'</p>';
  const pageList=()=>select('page','Page',doc.pages.map((p,i)=>[i,p.name]),pageIndex);
  const fmt=(n,key)=>pretty(n.params[key])+(n.definition.parameters[key].unit||'');
  const pickerList=()=>[...doc.nodes,...doc.cables].map(x=>[x.id,(x.module?'':'↗ ')+x.id+' · '+idName(x.id)]);
  function message(text='',warning=false){
    const status=$('rackNotice');
    status.textContent=text;status.classList.toggle('error',warning);status.hidden=!text;
  }
  function socket(id,side,pin){
    const output=side==='out';
    const start=linkStart;
    const complete=start&&(output?start.to:start.from);
    if(complete){
      const from=output?id:start.from,out=output?pin:start.out;
      const to=output?start.to:id,input=output?start.input:pin;
      if(compiled.nodes.get(from).outputs[out]!==compiled.nodes.get(to).inputs[input])
        return message('Choose a matching signal type.',true);
      return revise(r=>{
        const cable=M.wire(r,from,out,to,input);
        M.compile(r);
        selected=cable.id;linkStart=null;
      });
    }
    const same=start&&(output?start.from===id&&start.out===pin:start.to===id&&start.input===pin);
    if(same)linkStart=null;
    else if(output)link(id,pin);
    else link('','',id,pin);
    refresh();
  }
  function selectItem(id){
    if(tab==='Pages'){targetId=id;mapping=0}
    if(tab!=='Live'&&tab!=='Pages'&&tab!=='Firmware') tab='Design';
    learning='';selected=id;addMode=false;
    if(linkStart&&get(id)?.module){
      if(linkStart.from) link(linkStart.from,linkStart.out,id);
      else{
        const signal=compiled.nodes.get(linkStart.to)?.inputs[linkStart.input];
        const pin=Object.keys(compiled.nodes.get(id).outputs).find(k=>compiled.nodes.get(id).outputs[k]===signal);
        if(pin) link(id,pin,linkStart.to,linkStart.input);
      }
    }
    refresh();
  }
  function open(interest,seed,example=!!seed){
    if(typeof engine.useGraph!=='function'){
      const error=document.createElement('p');
      error.className='error';
      error.setAttribute('role','alert');
      error.textContent='The audio engine is out of date. Reload the page to open the rack.';
      bar.replaceChildren(error);
      bar.hidden=false;
      return;
    }
    stopAll();
    graphInPlanner=false;
    const graph=rackGraph(true,false);
    if(!doc||seed){
      planner.reset(example);
      doc=seed||M.capture(graph);
      if(!seed){
        const index=graph.nodes.findIndex(n=>n.id===interest);
        selected=doc.nodes[index]?.id;
      }else selected=doc.nodes.find(n=>n.choices.length>1)?.id;
      fit=doc.nodes.length>8;
    }
    // Keep observers in instrument mode until the rack and audio binding are ready.
    prepareRack(true);
    engine.useGraph(player);
    active=true;page=0;picker=false;target=-1;tab='Design';learning='';linkStart=null;notice('');
    document.body.classList.add('in-rack');
    $('play').before($('chord'));
    bar.hidden=editor.hidden=$('routing').hidden=false;
    renderRack();
  }
  function leave(){
    stopAll();engine.useGraph(null);
    active=false;learning='';addMode=false;linkStart=null;
    document.body.classList.remove('in-rack','in-planner');
    setHeading('Standard instrument');
    setGraphVisibility();
    $('view').before($('chord'));
    bar.hidden=editor.hidden=true;
    $('editRack').textContent='Resume rack';
    rebuild();draw();routeView.paint(true);
  }
  function setHeading(text){
    document.querySelector('.mast h1').textContent=text;
    document.title=text+' · miniMIDI';
  }
  function setGraphVisibility(){
    const hide=active&&tab==='Firmware'&&!graphInPlanner;
    $('viewport').hidden=document.querySelector('#routing .route-head').hidden=hide;
    const control=$('plannerGraph');
    if(control){
      control.setAttribute('aria-expanded',String(!hide));
      control.textContent=hide?'Show graph':'Hide graph';
    }
  }
  function prepareRack(reset){
    compiled=M.compile(doc);
    player.load(compiled,reset);
  }
  function refresh(reset=false,keepFields=false){
    prepareRack(reset);
    renderRack(keepFields);
  }
  function renderRack(keepFields=false){
    pageIndex=clamp(pageIndex,0,doc.pages.length-1);
    if(!get(selected)) selected=doc.nodes[0]?.id||'';
    if(!get(targetId)) targetId=selected;
    const planning=tab==='Firmware';
    document.body.classList.toggle('in-planner',planning);
    setHeading(planning?'Firmware planner':'Rack editor');
    if(!keepFields) bar.innerHTML='<div class="studio-nav">'+button('leave','‹ Instrument')+'<b>'+esc(doc.name)+'</b>'+
      (planning?'<button id="plannerGraph" data-rack="graph" aria-controls="viewport"></button>':'')+
      '<div class="rack-tabs">'+sections.map(t=>button('tab:'+t,t,t===tab)).join('')+'</div></div>'+
      '<div id="rackNotice" role="status" hidden></div>';
    setGraphVisibility();
    const mode=tab==='Design';
    const tools=$('rackTools');
    if(!keepFields) tools.innerHTML=mode?button('add','+ Module',addMode)+(channel?button('library','Library'):'')+button('connect','Connect',!!linkStart)+
      button('undo','Undo')+button('redo','Redo'):'';
    if(mode){
      tools.querySelector('[data-rack=undo]').disabled=!past.length;
      tools.querySelector('[data-rack=redo]').disabled=!future.length;
    }
    if(keepFields){
      // Changing a field on blur must preserve the button being clicked next.
      message();
      bar.querySelector('b').textContent=doc.name;
      for(const input of editor.querySelectorAll('select[data-field="pick"],select[data-field="mapTarget"]'))
        for(const [i,pair] of pickerList().entries()) input.options[i].textContent=pair[1];
      if(tab==='Pages') editor.querySelector('[data-field="page"]').selectedOptions[0].textContent=current().name;
      for(const field of editor.querySelectorAll('[data-field^="param:"]')){
        const p=compiled.nodes.get(selected).definition.parameters[field.dataset.field.slice(6)];
        field.min=p.min;field.max=p.max;
      }
    }else editor.innerHTML=tab==='Pages'?pagesUI():tab==='Firmware'?planner.render(compiled,doc):tab==='Files'?filesUI():designUI();
    if(addMode&&$("findModule")) $("findModule").oninput=e=>{editor.querySelector(".moduleGrid").innerHTML=cards(e.target.value)};
    draw();
    if(keepFields) updateReadings();
  }
  function revise(change,reset=false,keepFields=false){
    const next=structuredClone(doc);
    change(next);
    M.compile(next);
    past.push(doc);if(past.length>48) past.shift();
    future.length=0;doc=next;
    refresh(reset,keepFields);
  }
  function load(r,preservePlan=false,example=false){
    M.compile(r);
    if(!preservePlan) planner.reset(example);
    stopAll();pageIndex=0;selected=r.nodes[0]?.id||'';tab='Design';mapping=0;targetId='';fit=r.nodes.length>8;
    revise(x=>{for(const key of Object.keys(x)) delete x[key];Object.assign(x,r)},true);
  }
  function dropBindings(r,condition){
    for(const p of r.pages) p.controls=p.controls.filter(b=>!condition(b));
  }
  function remove(r,id){
    for(const n of r.nodes.filter(n=>n.midiSource===id||n.liveTarget===id))remove(r,n.id);
    const removed=new Set([id,...r.cables.filter(c=>c.from===id||c.to===id).map(c=>c.id)]);
    r.nodes=r.nodes.filter(n=>!removed.has(n.id));
    r.cables=r.cables.filter(c=>!removed.has(c.id));
    dropBindings(r,b=>removed.has(b.target));
  }
  function subtitle(n){
    if(tab==='Firmware'&&planner.headline(n)) return planner.headline(n);
    if(!n.on) return 'Off';
    const prefix=n.switchable?'◉ ':'';
    if(n.module==='surface') return 'Web MIDI / APC';
    if(n.display){
      const notes=player.displays.get(n.id);
      if(notes?.length) return notes.map(e=>pitch(e.note)).join(' ');
      return prefix+(n.frameBytes?n.frameBytes+' B display':n.low+'–'+n.high+' · CC '+n.params.cc);
    }
    if(n.module==='transpose') return prefix+signed(n.params.semitones)+' st';
    if(n.module==='cc') return 'CC '+n.cc+' · '+(n.result==null?'—':pretty(n.result));
    if(n.definition.op) return '= '+pretty(n.result);
    if(n.kind==='generator') return prefix+(n.choices.length>1?n.choices.length+' choices':n.group);
    const pin=Object.keys(n.params)[0];
    return prefix+(pin?pin+' '+fmt(n,pin):n.definition.name);
  }
  function policy(x){
    return row((tab==='Design'?select('policy','Live switch',[['fixed','Fixed on'],['switch','Switchable']],x.switchable?'switch':'fixed'):'')+
      (x.switchable?button('toggle',x.on?'On':'Off',x.on):tab==='Live'?'<span class="rack-pin">Fixed on</span>':'')+
      (tab==='Design'?button('bind','Map to page')+button('remove','Remove',false,'danger'):''));
  }
  function alternatives(n){
    const t=T[n.module];
    if(!t.family) return '';
    const choices=n.choices.map(k=>[k,T[k].name]);
    const unused=Object.values(T).filter(x=>x.family===t.family&&!n.choices.includes(x.key));
    let html=choices.length>1?select('program','Current module',choices,n.module):'<b>'+esc(t.name)+'</b>';
    if(tab==='Design'){
      if(unused.length) html+=select('allow','Allowed replacements',[['','+ Add option'],...unused.map(x=>[x.key,x.name])],'');
      if(choices.length>1) html+=choices.map(([k,label])=>k===n.module?'':button('exclude:'+k,label+' ×')).join('');
    }
    return row(html);
  }
  function ports(n){
    const list=(pins,input)=>Object.entries(pins).map(([pin,kind])=>{
      const key=input?'incoming':'outgoing';
      const cables=doc.cables.filter(c=>input?c.to===n.id&&c.in===pin:c.from===n.id&&c.out===pin);
      return '<div class="port-line"><button class="pin '+kind+'" data-rack="'+key+':'+pin+'">'+
        (input?'↘ ':'↗ ')+esc(pin)+' <small>'+kind+'</small></button>'+
        cables.map(c=>button('pick:'+c.id,(c.on?'':'○ ')+idName(input?c.from:c.to))).join('')+'</div>';
    }).join('');
    return '<div class="pin-bank">'+(Object.keys(n.inputs).length?'<div>'+title('Inputs')+list(n.inputs,true)+'</div>':'')+
      (Object.keys(n.outputs).length?'<div>'+title('Outputs')+list(n.outputs,false)+'</div>':'')+'</div>';
  }
  function parameterRows(n){
    return Object.entries(n.definition.parameters).map(([pin,p])=>{
      const link=compiled.targets.get(n.id+'.'+pin),source=link&&compiled.nodes.get(link.from);
      const full=T[n.module].parameters[pin];
      const field=n.module==='sequencer'&&pin==='mode'?
        select('param:mode','Mode',['Stop','Play','Overdub','Replace','Erase','Live']
          .map((label,id)=>[id,label]).filter(([id])=>id>=p.min&&id<=p.max),n.values[pin]):
        num('param:'+pin,pin+(p.unit?' · '+p.unit:''),n.values[pin],p.min,p.max,p.step);
      return row(field+
        (link?button('pick:'+source.id,'← '+source.label)+'<output data-reading="'+n.id+':'+pin+'">'+fmt(n,pin)+'</output>':
        button('cc:'+pin,'Map CC'))+button('bind:'+pin,'Map pad / knob'))+
        '<details class="param-range"><summary>Live range · '+pin+'</summary>'+
        row(num('low:'+pin,'Min',p.min,full.min,full.max,p.step)+num('high:'+pin,'Max',p.max,full.min,full.max,p.step))+
        (link?muted('The incoming signal drives this parameter. Its local setting takes over when the cable is off.'):'')+'</details>';
    }).join('');
  }
  function ccUI(n){
    const inputs=compiled.order.filter(x=>x.kind==='surface'||x.module==='midiIn');
    return row(select('midiSource','From',[['','Any input'],...inputs.map(x=>[x.id,x.label+' · '+x.id])],n.midiSource||'')+num('cc','CC',n.cc,0,119)+select('channel','MIDI channel',[[0,'All'],...range(16).map(i=>[i+1,i+1])],n.channel)+
      button('learn',learning?'Cancel learn':'Learn CC',!!learning)+num('min','From',n.min,-16000,16000,.01)+num('max','To',n.max,-16000,16000,.01))+
      row('<label>Test CC <input id="ccPreview" type="range" min="0" max="127" value="'+ccPreview+'"></label><output id="ccReadout">'+
      esc(lastCC||'Move the slider or send a CC.')+'</output>');
  }
  function cards(query){
    const words=query.toLowerCase().trim().split(/\s+/);
    return Object.values(T).filter(t=>words.every(w=>
      [t.name,t.group,t.key,...Object.values(t.inputs),...Object.values(t.outputs)].join(' ').toLowerCase().includes(w)
    )).map(t=>'<div class="moduleTile"><button data-rack="addType:'+esc(t.key)+'"><strong>+ '+esc(t.name)+'</strong><small>'+
      esc([...new Set(Object.values(t.inputs))].join(' / ')||'Source')+' → '+
      esc([...new Set(Object.values(t.outputs))].join(' / ')||'Output')+'</small></button>'+
      codeLink(t.key)+'</div>').join('')||muted('No matching modules');
  }
  function codeLink(id){
    return '<a class="sourceLink" target="_blank" rel="noopener" href="native/?module='+encodeURIComponent(id)+'">C++</a>';
  }
  function addUI(){
    const groups=[...new Set(Object.values(T).map(t=>t.group))];
    const t=T[chosenType];
    const selectType='<label>Module<select data-field="newModule">'+groups.map(group=>'<optgroup label="'+group+'">'+
      Object.values(T).filter(k=>k.group===group).map(v=>opt(v.key,v.name,chosenType)).join('')+'</optgroup>').join('')+'</select></label>';
    const desc=pins=>Object.entries(pins).map(([k,v])=>k+' ('+v+')').join(', ')||'—';
    return row('<input type="search" id="findModule" placeholder="Find a module or signal" aria-label="Find a module or signal">'+button('cancel','Close'))+
      '<div class="moduleGrid">'+cards('')+'</div><details><summary>Browse by family</summary>'+row(select('family','Family',groups.map(g=>[g,g]),t.group)+selectType+button('create','Add module',false,'hot')+button('browse','Browse inventory')+button('cancel','Cancel'))+
      muted('Inputs · '+desc(t.inputs)+'   →   Outputs · '+desc(t.outputs))+'</details>';
  }
  function connectUI(){
    const {from,out,to,input}=linkStart;
    const source=compiled.nodes.get(from),sink=compiled.nodes.get(to);
    const pl=(pin,type)=>pin+' · '+type;
    const choices=(output)=>[...compiled.nodes.values()].flatMap(n=>Object.entries(output?n.outputs:n.inputs).map(([k,v])=>
      [n.id+':'+k,n.label+' · '+pl(k,v),v]));
    const all=choices(true),dest=choices(false);
    const type=source?.outputs[out]||sink?.inputs[input];
    const options=(items,restrict)=>[['','Choose a port'],...items.filter(o=>!restrict||!type||o[2]===type).map(o=>o.slice(0,2))];
    return row(select('outlet','From',options(all,!source),from+':'+out)+'<span>→</span>'+
      select('inlet','To',options(dest,!!source),to+':'+input)+button('wire','Connect ports',false,'hot')+button('cancel','Cancel'))+
      muted('Pick named ports. Use a MIDI or audio delay line to close a feedback loop.');
  }
  function displayCard(n){
    const grid=n.pixels?`<div class="feedbackPixels" style="--cols:${n.pixels===88?11:Math.min(8,n.pixels)}" aria-hidden="true">${'<i></i>'.repeat(n.pixels)}</div>`:'';
    return `<article class="panelPreview" data-display="${esc(n.id)}">
      <small>${esc(n.label)} · ${esc(n.inventory)}</small>${grid}<output></output></article>`;
  }
  function paintDisplays(displays){
    for(const card of editor.querySelectorAll('[data-display]')){
      const n=compiled.nodes.get(card.dataset.display);
      if(!n?.display) continue;
      const notes=displays.get(n.id)||[],active=new Map();
      for(const e of notes) active.set(n.pixels===1?0:e.note-n.params.first,e.velocity);
      const pixels=card.querySelectorAll('i');
      pixels.forEach((lamp,i)=>{
        const level=(active.get(i)||0)*n.params.brightness/12700;
        lamp.style.opacity=.13+.87*level;
        lamp.classList.toggle('lit',level>0);
      });
      const value=n.module==='oled'?'Value '+n.params.value:n.result!=null?'CC '+n.params.cc+' · '+n.result:'';
      const signal=notes.length?[...new Set(notes.map(e=>pitch(e.note)))].join(' '):'Idle';
      const text=n.on?[signal,value].filter(Boolean).join('  ·  '):'Off';
      const out=card.querySelector('output');
      if(out.textContent!==text) out.textContent=text;
      const label=$('drawing').querySelector('[data-node="'+n.id+'"] span');
      if(label&&label.textContent!==subtitle(n)) label.textContent=subtitle(n);
    }
  }
  function moduleHint(n){
    if(n.kind==='surface'&&n.module!=='surface')
      return 'Notes '+n.low+'–'+n.high+' → keys. Wire in to select a source. Feedback only drives the panel. The selected CC drives value.';
    if(n.kind==='buttons') return 'Send test plays note. Map control to a knob, CC or parameter cable to drive value.';
    return ({
      analysis:'Audio above the peak threshold holds a MIDI note. Enable sound to audition.',
      oled:'128 × 64 monochrome · 1,024 B. Connect MIDI notes or a parameter to value.',
      filter:'Pass notes from low through high, inclusive.',
      channelMux:'Assign the two sources to channels A and B on one MIDI stream.',
      channelDemux:'Send the two selected MIDI channels to separate outputs. Other channels are ignored.',
      scale:'Root 0 = C. Set minor to 0 for major, 1 for natural minor. Out-of-scale notes move down.',
      arp:'Ascending eighth notes. An optional clock connection enables the internal clock while its source is on.',
      audioMux:'A and B form a stereo stream. Connect Audio DEMUX to recover the two channels.',
      sequencer:'Live passes notes through without recording. Overdub records every routed note and repeats it each cycle.'
    })[n.module]||'';
  }
  function designUI(){
    if(addMode) return addUI();
    if(linkStart) return connectUI();
    const x=get(selected),n=compiled.nodes.get(selected),edit=tab==='Design';
    if(!x) return muted('Choose + Module to add a source or instrument.');
    const selector=select('pick',n?'Module':'Cable',pickerList(),selected);
    const header=row(selector+(n&&edit?codeLink(n.module):'')+policy(x));
    if(!n){
      const edge=compiled.edges.find(e=>e.id===selected);
      const opts=Object.values(T).filter(t=>Object.values(t.inputs).includes(edge.type)&&Object.values(t.outputs).includes(edge.type));
      return header+row('<span class="pin '+edge.type+'">'+esc(x.out+' → '+x.in+' · '+edge.type)+'</span>'+
        (edit&&opts.length?select('insert','Insert between ports',[['','+ Insert module'],...opts.map(t=>[t.key,t.name])],''):''));
    }
    const fields=input('label','Label',n.label,'maxlength="40"')+
      (n.bus?num('bus','TDM channel',n.bus,1,32):'')+(n.track?num('track','Track',n.track,1,16):'')+
      (['audioIn','midiIn','surface','buttons'].includes(n.kind)?button('test','Send test'):'')+
      (n.track?button('arm',recording?'Disarm recording':'Arm recording',recording):'');
    const config=edit?row(fields)+(moduleHint(n)?muted(moduleHint(n)):'')+(n.module==='cc'?ccUI(n):parameterRows(n)):'';
    const live=!edit&&Object.keys(n.params).length?'<p class="rack-hint">'+Object.keys(n.params).map(k=>
      k+' <output data-reading="'+n.id+':'+k+'">'+fmt(n,k)+'</output>').join(' · ')+'</p>':'';
    const panels=edit?(n.display?[n]:[]):compiled.order.filter(m=>m.display);
    return header+'<div class="rack-columns"><div>'+alternatives(n)+config+live+'</div>'+(edit?ports(n):'')+'</div>'+
      (panels.length?'<div class="feedbackRack">'+panels.map(displayCard).join('')+'</div>':'');
  }
  function controlName(b){
    if(b.label) return b.label;
    if(b.action==='toggle') return idName(b.target);
    if(b.action==='select') return T[b.choice].name;
    return b.pin+(b.action==='set'?' '+b.value:'');
  }
  function pageAction(b){
    const n=get(b.target);
    if(b.action==='toggle') return n.on;
    if(b.action==='select') return n.module===b.choice;
    return n.values[b.pin]===b.value;
  }
  function pagesUI(){
    const x=get(targetId),p=current();
    const options=[];
    if(x?.switchable) options.push(['toggle','Toggle · '+idName(targetId)]);
    if(x?.choices?.length>1) for(const key of x.choices) options.push(['select:'+key,'Choose · '+T[key].name]);
    for(const key of Object.keys(x?.values||{})){
      options.push(['set:'+key,'Set · '+key],['knob:'+key,'Turn · '+key]);
    }
    const choice=options.find(o=>o[0]===mapping)?.[0]||options[0]?.[0];
    mapping=choice;
    const [action,pin]=(choice||'').split(':'),knob=action==='knob';
    const positions=range(knob?8:40).map(i=>{
      const b=p.controls.find(b=>b.position===i+1&&(b.action==='knob')===knob);
      return [i+1,(knob?'K'+(i+1):'Pad '+padNumber(i))+(b?' · '+controlName(b):''),!!b];
    });
    let form=select('mapTarget','Module or cable',pickerList(),targetId);
    if(choice){
      form+=select('mapping','Action',options,choice)+
        select('position',knob?'Knob':'Pad',positions.map(o=>o.slice(0,2)),positions.find(x=>!x[2])?.[0]||1);
      if(action==='set'){
        const s=compiled.nodes.get(x.id).definition.parameters[pin];
        form+=num('mappedValue',pin,x.values[pin],s.min,s.max,s.step);
      }
      form+=input('caption','Pad / knob label','','maxlength="20" placeholder="Automatic"')+button('applyMap','Assign',false,'hot');
    }
    const list=p.controls.map((b,i)=>button('unbind:'+i,(b.action==='knob'?'K':'P')+b.position+' · '+controlName(b)+' ×')).join('');
    return row(pageList()+input('pageName','Page name',p.name,'maxlength="32"')+button('newPage','+ Page')+
      (doc.pages.length>1?button('deletePage','Remove page',false,'danger'):''))+
      row(form)+(choice?muted('Assign replaces the control at this position. The pad grid and knobs below play this page.'):
        muted('This item is fixed. Enable its switch, add alternatives or select an adjustable module.'))+
      (list?row(list):'');
  }
  function projection(){
    const offered=new Set(),active=new Set(),dependencies=new Set(),buses=[],issues=[];
    for(const n of compiled.order){
      if(n.on) active.add(n.module);
      for(const key of n.choices){
        offered.add(key);
        for(const ref of T[key].inventory.split(' ')) dependencies.add(ref);
        if(!available(T[key].program??0)) issues.push(n.label+' needs SD for '+T[key].name+'.');
      }
      const incoming=compiled.edges.filter(e=>e.to===n.id&&e.on);
      if(n.bus) buses.push({channel:n.bus,signal:n.module==='tdmMidi'?'midi':'audio',
        writer:incoming[0]?.from||null,readers:n.outgoing.filter(e=>e.on).map(e=>e.to)});
      if(n.on) for(const [k,type] of Object.entries(n.inputs))
        if(['midi','audio'].includes(type)&&!n.optional?.includes(k)&&!incoming.some(e=>{
          const source=compiled.nodes.get(e.from);
          return e.toPort===k&&(source.on||M.bypass(source.kind));
        }))
          issues.push(n.label+' · '+k+' has no active input.');
    }
    return {format:'miniMIDI.rack-requirements',version:1,rack:doc,
      initialModules:[...active],allModules:[...offered],capabilities:[...dependencies].sort(),
      additionalRequests:planner.model?.settings.requests||[],
      instances:compiled.order.map(n=>({id:n.id,inputs:n.inputs,outputs:n.outputs,
        limits:Object.fromEntries(Object.entries(n.definition.parameters).map(([k,p])=>[k,[p.min,p.max]]))})),
      switchable:[...doc.nodes,...doc.cables].filter(o=>o.switchable).map(o=>o.id),
      evaluationOrder:compiled.order.map(n=>n.id),streams:buses,
      paths:compiled.edges.map(e=>({id:e.id,type:e.type,delayed:e.delayed})),review:issues};
  }
  function firmwareUI(){
    const report=projection();
    const stats=[[doc.nodes.length,'Instances'],[report.allModules.length,'Unique modules'],[report.switchable.length,'Switches'],
      [doc.nodes.filter(n=>n.choices.length>1).length,'Replaceable'],[report.streams.length,'TDM streams'],[doc.pages.length,'Pages']];
    const bag=keys=>keys.map(k=>T[k].name).join(' · ')||'None';
    return library.catalogue(report,planner.model.settings)+title('Rack requirements')+
      '<div class="rack-stats">'+stats.map(([v,t])=>'<div><b>'+v+'</b>'+t+'</div>').join('')+'</div>'+
      row(button('manifest','Export requirements',false,'hot')+muted('Musical requirements for placement. CPU, memory and timing still need a hardware profile.'))+
      '<div class="rack-columns"><div>'+title('Current modules')+muted(bag(report.initialModules))+
      title('Additional alternatives')+muted(bag(report.allModules.filter(k=>!report.initialModules.includes(k))))+
      title('Capabilities')+muted(report.capabilities.join(' · '))+
      (report.additionalRequests.length?title('Additional firmware requests')+
        report.additionalRequests.map(id=>muted(id+' · '+FirmwareCatalogue[id].title)).join(''):'')+
      '</div><div>'+title('Review')+
      muted(report.review.join(' ')||'No open signal inputs detected.')+
      doc.nodes.filter(n=>n.choices.length>1).map(n=>muted(n.id+' · '+bag(n.choices))).join('')+
      report.streams.map(s=>muted(busLabel(s.channel)+' · '+s.signal+' · '+(s.writer||'open')+' → '+s.readers.join(', '))).join('')+'</div></div>';
  }
  function filesUI(){
    const files=[];
    try{for(const k of Object.keys(localStorage)) if(k.startsWith(storage)) files.push([k,k.slice(storage.length)])}catch{}
    return row(input('name','Rack name',doc.name,'maxlength="64"')+button('save','Save in browser',false,'hot')+
      button('export','Export YAML')+'<label class="file-label">Import YAML<input type="file" id="rackUpload" accept=".yml,.yaml,.json"></label>')+
      row((files.length?select('saved','Saved racks',files.sort(),storage+doc.name)+button('load','Open'):'')+
        button('original','From instrument')+button('empty','New rack')+button('example','Split keys')+
        button('distributed','Split keys · TDM')+button('panels','Panel monitor'))+
      muted('Racks include modules, routes, controls and pages. Steps use tracks in the current song. Opening another rack can be undone.');
  }
  function download(value,suffix=''){
    const data=rackYaml.dump(value,{noRefs:true,lineWidth:120});
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([data],{type:'application/yaml'}));
    a.download=(doc.name.replace(/[^a-zA-Z0-9_-]+/g,'-')||'rack')+suffix+'.yaml';
    a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  }
  function link(from='',out='',to='',input=''){
    const start=compiled.nodes.get(from),end=compiled.nodes.get(to);
    if(start&&!out) out=Object.keys(start.outputs)[0]||'';
    const kind=start?.outputs[out];
    if(end&&end.inputs[input]!==kind&&kind) input=Object.keys(end.inputs).find(k=>end.inputs[k]===kind)||'';
    linkStart={from,out,to,input};
    addMode=false;
  }
  function switchTab(next){
    tab=next;learning='';linkStart=null;addMode=false;mapping='';targetId=selected;
    refresh();
  }
  function browse(text=''){
    if(!active) open('');
    library.mode('modules',text);
    planner.show('Inventory');
    switchTab('Firmware');
    bar.scrollIntoView({block:'start'});
  }
  function field(key){return editor.querySelector('[data-field="'+key+'"]')?.value}
  function use(action,values){
    const [key,arg]=action.split(':');
    if(key==='socket')return socket(...action.split(':').slice(1));
    if(key==='leave') return leave();
    if(key==='graph'){
      graphInPlanner=!graphInPlanner;
      setGraphVisibility();
      if(graphInPlanner) routeView.paint(true);
      return;
    }
    if(key==='trace'){trace=!trace;routeView.paint(true);return}
    if(key==='tab') return switchTab(arg);
    if(key==='page') return turnPage(+arg);
    if(key==='pick') return selectItem(arg);
    if(key==='undo'||key==='redo'){
      const from=key==='undo'?past:future,to=key==='undo'?future:past;
      if(from.length){
        to.push(doc);doc=from.pop();linkStart=null;addMode=false;learning='';refresh(true);
      }
      return;
    }
    if(key==='save'){
      const name=storage+doc.name;
      if(read(name)&&!window.confirm('Replace “'+doc.name+'” in this browser?')) return;
      localStorage.setItem(name,JSON.stringify(doc));refresh();message('Saved “'+doc.name+'” in this browser.');return;
    }
    if(key==='load') return load(JSON.parse(read(field('saved'))));
    if(key==='original') return load(M.capture(rackGraph(true,false)));
    if(key==='empty') return load(M.blank());
    if(key==='example') return load(M.example(),false,true);
    if(key==='distributed') return load(BlockPlan.distributed(),false,true);
    if(key==='panels'){load(M.panels());switchTab('Live');return}
    if(key==='export') return download(doc);
    if(key==='manifest') return download(projection(),'-requirements');
    if(key==='library')return window.open('inventory.html?rack='+rackId+'#catalogue','_blank','noopener');
    if(key==='browse') return browse();
    if(key==='catalogue'){library.mode(arg);renderRack();return}
    if(key==='addType'){
      chosenType=arg;
      revise(r=>{
        const n=M.add(r,arg);
        for(const pin of Object.keys(n.values)) if(Object.hasOwn(values||{},pin))n.values[pin]=values[pin];
        M.compile(r);selected=n.id;fit=false;
        tab='Design';addMode=false;linkStart=null;learning='';
      });
      document.querySelector('[data-node="'+selected+'"]')?.scrollIntoView({block:'nearest',inline:'center'});return;
    }
    if(key==='add'){
      linkStart=null;addMode=!addMode;refresh();
      if(addMode){
        const search=$('findModule');
        search.focus({preventScroll:true});editor.scrollIntoView({block:'start'});
      }
      return;
    }
    if(key==='cancel'){linkStart=null;addMode=false;refresh();return}
    if(key==='connect'||key==='outgoing'||key==='incoming'){
      const m=compiled.nodes.get(selected);
      if(key==='incoming') link('','',selected,arg);
      else if(linkStart&&key==='connect') linkStart=null;
      else link(m&&Object.keys(m.outputs).length?selected:'',arg||'');
      refresh();return;
    }
    if(key==='bind'){switchTab('Pages');if(arg){mapping='knob:'+arg;refresh()}return}
    if(key==='learn'){
      learning=learning?'':selected;refresh();
      if(learning) message('Move a control on the selected MIDI input. Use Connect MIDI to choose a keyboard.');
      return;
    }
    if(key==='test') return player.preview(selected);
    if(key==='arm'){recording=!recording;refresh();return}
    if(key==='newPage'){
      let i=doc.pages.length+1;
      while(doc.pages.some(p=>p.name==='Page '+i)) i++;
      pageIndex=doc.pages.length;
      revise(r=>r.pages.push({name:'Page '+i,controls:[]}));return;
    }
    if(key==='deletePage') return revise(r=>r.pages.splice(pageIndex,1));
    if(key==='unbind') return revise(r=>r.pages[pageIndex].controls.splice(+arg,1));
    if(key==='applyMap'){
      const [action,what]=mapping.split(':'),position=+field('position');
      const extra={label:field('caption').trim()};
      if(action==='select') extra.choice=what;
      if(action==='knob'||action==='set') extra.pin=what;
      if(action==='set') extra.value=+field('mappedValue');
      revise(r=>{
        const p=r.pages[pageIndex];
        p.controls=p.controls.filter(b=>b.position!==position||(b.action==='knob')!==(action==='knob'));
        M.bind(p,targetId,action,position,extra);
      });
      message('Assigned '+(action==='knob'?'K':'pad ')+position+' on '+current().name+'.');return;
    }
    if(key==='wire'){
      const [from,out]=field('outlet').split(':'),[to,input]=field('inlet').split(':');
      revise(r=>{const c=M.wire(r,from,out,to,input);M.compile(r);selected=c.id;linkStart=null});
      return;
    }
    if(key==='create'){
      revise(r=>{const n=M.add(r,chosenType);M.compile(r);selected=n.id;addMode=false;fit=true});
      return;
    }
    if(key==='remove') return revise(r=>remove(r,selected));
    if(key==='toggle') return operate({target:selected,action:'toggle'});
    if(key==='exclude'){
      revise(r=>{
        const n=M.byId(r,selected);
        n.choices=n.choices.filter(k=>k!==arg);
        dropBindings(r,b=>b.target===selected&&b.action==='select'&&(b.choice===arg||n.choices.length===1));
      });return;
    }
    if(key==='cc'){
      revise(r=>{
        const p=compiled.nodes.get(selected).definition.parameters[arg];
        const cc=M.add(r,'cc');cc.min=p.min;cc.max=p.max;
        M.wire(r,cc.id,'value',selected,arg);selected=cc.id;
      });
      message('Set the CC number and range, or use Learn CC.');return;
    }
  }
  function change(key,value){
    if(key==='pick') return selectItem(value);
    if(key==='page'){pageIndex=+value;refresh();return}
    if(key==='mapTarget'){targetId=selected=value;mapping='';refresh();return}
    if(key==='mapping'){mapping=value;refresh();return}
    if(key==='newModule'||key==='family'){
      chosenType=key==='family'?Object.values(T).find(t=>t.group===value).key:value;
      refresh();editor.querySelector('.moduleGrid + details').open=true;return;
    }
    if(key==='outlet'||key==='inlet'){
      const [id,pin]=value.split(':');
      if(key==='outlet') link(id,pin,linkStart.to,linkStart.input);
      else link(linkStart.from,linkStart.out,id,pin);
      refresh();return;
    }
    if(key==='program') return operate({target:selected,action:'select',choice:value});
    if(['position','mappedValue','caption','saved'].includes(key)) return;
    revise(r=>{
      const x=M.byId(r,selected);
      if(key==='name') r.name=value.trim();
      else if(key==='pageName') r.pages[pageIndex].name=value.trim();
      else if(key==='policy'){
        x.switchable=value==='switch';
        if(!x.switchable){x.on=true;dropBindings(r,b=>b.action==='toggle'&&b.target===selected)}
      }else if(key==='allow'&&value) x.choices.push(value);
      else if(key==='label') x.label=value.trim();
      else if(key.startsWith('param:')) x.values[key.slice(6)]=+value;
      else if(key.startsWith('low:')||key.startsWith('high:')){
        const [bound,pin]=key.split(':'),s=T[x.module].parameters[pin];
        x.ranges??={};
        const limits=x.ranges[pin]??=[s.min,s.max];
        limits[bound==='low'?0:1]=+value;
      }
      else if(key==='insert'&&value){
        const type=compiled.edges.find(e=>e.id===selected).type;
        const t=T[value],node=M.add(r,value);
        const first=ports=>Object.keys(ports).find(pin=>ports[pin]===type);
        M.wire(r,node.id,first(t.outputs),x.to,x.in);
        x.to=node.id;x.in=first(t.inputs);selected=node.id;
      }else if(key==='midiSource'){
        if(value)x.midiSource=value;
        else delete x.midiSource;
      }else if(['channel','cc','min','max','bus','track'].includes(key)) x[key]=+value;
    },false,/^(name|pageName|label|param:|low:|high:|track|bus|cc|min|max)/.test(key));
  }
  function attempt(fn){
    try{fn()}catch(e){refresh();message(e.message||'Unable to apply this change.',true)}
  }
  function operate(b){
    const x=get(b.target);
    if(b.action==='toggle'&&!x.switchable) return;
    if(b.action==='select'){
      if(!x.choices.includes(b.choice)) return;
      if(!available(T[b.choice].program??0)){message('This choice needs an SD card.',true);return}
    }
    revise(r=>{
      const n=M.byId(r,b.target);
      if(b.action==='toggle') n.on=!n.on;
      if(b.action==='select') n.module=b.choice;
      if(b.action==='set'||b.action==='knob') n.values[b.pin]=b.value;
    });
  }
  function turnPage(d){
    pageIndex=(pageIndex+d+doc.pages.length)%doc.pages.length;refresh();
  }
  function layout(){
    headings=range(5).map(i=>'Pads '+padNumber(i*8));
    for(const b of current().controls) if(b.action!=='knob'){
      const name=controlName(b),on=pageAction(b),caption=name.length>8?name.slice(0,7)+'…':name;
      const eligible=b.action!=='select'||available(T[b.choice].program??0);
      pad(b.position-1,caption,b.action==='toggle'?'mint':b.action==='select'?'violet':'amber',on,
        !eligible?'No SD':b.action==='toggle'?on?'On':'Off':b.action==='select'?'Choose':'Set',eligible?'ready':'dim');
      pads[b.position-1].description=controlName(b)+' · '+idName(b.target);
    }
  }
  function turn(i,delta){
    const b=current().controls.find(b=>b.action==='knob'&&b.position===i);
    if(!b) return;
    const n=compiled.nodes.get(b.target),s=n.definition.parameters[b.pin];
    const step=['add','subtract','multiply','min','max'].includes(n.module)?.05:Math.max(s.step,Math.floor((s.max-s.min)/127));
    const value=+clamp(n.values[b.pin]+delta*step,s.min,s.max).toFixed(3);
    operate({...b,value});
  }
  function toolbox(){
    $('strip').hidden=true;
    $('toolbar').innerHTML='<h2>'+esc(current().name)+'</h2>'+row(button('page:-1','‹ Page')+
      '<span>'+(pageIndex+1)+' / '+doc.pages.length+'</span>'+button('page:1','Page ›'));
    $('context').textContent=current().controls.length?'Use the assigned controls or switch pages.':'Use Pages to assign a module, cable or parameter to this grid.';
    $('actions').innerHTML='<div class="legend"><span class="mint">Switch</span><span class="violet">Choose</span><span class="amber">Value</span></div>';
  }
  function inspect(){
    const knobs=current().controls.filter(b=>b.action==='knob').sort((a,b)=>a.position-b.position);
    $('inspector').innerHTML='<h2>Page controls</h2><div id="rackMeter" class="readout"></div>'+
      (knobs.length?knobs.map(b=>{
        const n=compiled.nodes.get(b.target),param=n.definition.parameters[b.pin];
        const math=!!n.definition.op&&!n.ranges?.[b.pin];
        const span=math?Math.max(2,Math.abs(n.values[b.pin])):0;
        return '<label class="rk-knob">K'+b.position+' · '+esc(b.label||n.label+' · '+b.pin)+
          '<output data-reading="'+n.id+':'+b.pin+'">'+fmt(n,b.pin)+'</output>'+
          '<input type="range" min="'+(math?-span:param.min)+'" max="'+(math?span:param.max)+'" step="'+param.step+
          '" data-knob="'+b.position+'" value="'+n.values[b.pin]+'"></label>';
      }).join(''):muted('No knobs assigned on this page.'))+
      '<p id="rackCC">'+esc(lastCC)+'</p><div id="monitor"></div>';
  }
  function meter(){
    paintDisplays(player.displays);
    const notes=player.voices().map(v=>pitch(v.note));
    if($('rackMeter')) $('rackMeter').textContent=notes.length?notes.join(' · '):'Play the keys to audition';
    if($('monitor')) $('monitor').innerHTML=monitor();
    $('state').textContent=doc.name+' · '+current().name+' · '+(running?'Step '+padNumber(head):'Stopped');
  }
  function updateReadings(){
    for(const el of document.querySelectorAll('[data-reading]')){
      const [id,pin]=el.dataset.reading.split(':');
      el.textContent=fmt(compiled.nodes.get(id),pin);
    }
    for(const el of $('drawing').querySelectorAll('[data-node]'))
      el.querySelector('span').textContent=subtitle(compiled.nodes.get(el.dataset.node));
    if($('rackCC')) $('rackCC').textContent=lastCC;
    if($('ccReadout')) $('ccReadout').textContent=lastCC;
    meter();
  }
  function receive(channel,cc,value,source){
    if(learning){
      const id=learning;learning='';
      revise(r=>Object.assign(M.byId(r,id),{channel,cc}));
      message('Learned CC '+cc+' on channel '+channel+'.');
    }
    const hit=player.cc(channel,cc,value,source);
    if(hit){
      lastCC='Ch '+channel+' · CC '+cc+' · '+value;ccPreview=value;
      if($('ccPreview')) $('ccPreview').value=value;
      updateReadings();
    }
    return hit;
  }
  document.addEventListener('click',e=>{
    const button=e.target.closest('[data-rack]');
    if(active&&button) attempt(()=>use(button.dataset.rack,button.dataset.initial?JSON.parse(button.dataset.initial):null));
  });
  document.addEventListener('change',async e=>{
    if(!active) return;
    const el=e.target;
    if(el.id==='rackUpload'&&el.files.length){
      try{
        const data=await el.files[0].text();
        const rack=rackYaml.load(data,{schema:rackYaml.JSON_SCHEMA});
        if(active) load(rack);
      }catch(error){message('Could not open rack. '+error.message,true)}
      el.value='';
    }else if(el.dataset.field) attempt(()=>change(el.dataset.field,el.value));
    else if(el.dataset.knob){
      const b=current().controls.find(b=>b.action==='knob'&&b.position===+el.dataset.knob);
      operate({...b,value:+el.value});
    }
  });
  document.addEventListener('input',e=>{
    if(!active) return;
    const el=e.target;
    if(el.id==='librarySearch'||el.id==='libraryGroup') return library.search(el,projection(),planner.model.settings);
    if(el.id==='ccPreview'){
      const n=get(selected);
      receive(n.channel||1,n.cc,+el.value,n.midiSource);
    }else if(el.dataset.knob){
      const b=current().controls.find(b=>b.action==='knob'&&b.position===+el.dataset.knob);
      compiled.nodes.get(b.target).values={...get(b.target).values,[b.pin]:+el.value};
      player.load(compiled);
      updateReadings();
    }
  });
  return {get wiring(){return active&&tab==='Design'},get socketStart(){return linkStart},open,browse,pick:selectItem,subtitle,layout,turn,turnPage,toolbox,inspect,meter,receive,projection,panel:player.panel,
    showLive:()=>switchTab('Live'),
    showPlan:(key,withGraph=false)=>{graphInPlanner=withGraph;planner.show(key);switchTab('Firmware')},get placement(){return planner.model},
    get active(){return active},get name(){return doc.name},get plan(){return compiled},
    get selected(){return selected},get trace(){return trace},get fit(){return fit},set fit(value){fit=value},
    knobLabel(i){
      const b=current().controls.find(b=>b.action==='knob'&&b.position===i);
      return b?controlName(b):'';
    },
    pad(i){
      const binding=current().controls.find(b=>b.action!=='knob'&&b.position===i+1);
      if(binding) attempt(()=>operate(binding));
    }
  };
}
