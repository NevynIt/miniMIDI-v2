'use strict';
// The graph is a projection of the executable plan. Hide unused slot defaults,
// keep through cables, and follow both sides of a TDM port across slots.
function rackGraph(whole,controls){
  const sequenced=plan.parts.map((p,i)=>p.sequence&&pattern(i).some(c=>c.length));
  const used=new Set(),mixed=new Set();
  for(const [i,p] of plan.parts.entries()){
    if(p.layers.size||sequenced[i]||p.pre.fx.length||p.post.fx.length||plan.recording&&i===slot) used.add(i);
    if([...p.layers.values()].some(m=>m.kind==='generator')||p.post.fx.length) mixed.add(i);
  }
  for(const r of plan.routes){
    if(r.sink.owner!==null) used.add(r.sink.owner);
    if(r.source.owner!==null&&(r.sink.kind!=='audioOut'||r.fx.length)) used.add(r.source.owner);
    if(r.sink.kind==='audioChannel') mixed.add(r.sink.owner);
    if(r.source.kind==='audioChannel'&&(r.sink.kind!=='audioOut'||r.fx.length)) mixed.add(r.source.owner);
  }
  const visible=m=>m.owner===null||used.has(m.owner)&&(m.kind!=='sequencer'||sequenced[m.owner]||m.armed)&&
    (m.kind!=='audioChannel'||mixed.has(m.owner));
  let edges=plan.edges.filter(e=>(controls||e.type==='midi'||e.type==='audio')&&
    (e.fromPort!=='play'||sequenced[plan.nodes.get(e.from).owner])&&
    visible(plan.nodes.get(e.from))&&visible(plan.nodes.get(e.to)));
  const ids=new Set(edges.flatMap(e=>[e.from,e.to]));
  if(!whole){
    const focus=[...ids].filter(k=>plan.nodes.get(k).owner===slot);
    const paths=traceGraph(edges,focus);
    edges=edges.filter(e=>paths.has(e));
  }
  const keys=new Set(edges.flatMap(e=>[e.from,e.to]));
  return {nodes:[...keys].map(id=>plan.nodes.get(id)),edges};
}

// Never switch direction midway through a trace. Two slots sharing an output
// do not automatically feed each other.
function traceGraph(edges,focus){
  const paths=new Set();
  for(const [from,to] of [['from','to'],['to','from']]){
    const seen=new Set(focus);
    for(const id of seen) for(const edge of edges) if(edge[from]===id){
      paths.add(edge);
      seen.add(edge[to]);
    }
  }
  return paths;
}
function graphLayout(graph,width,ports=false){
  const {nodes,edges}=graph;
  const vertical=ports||width<690;
  const boxes=new Map(nodes.map(n=>[n.id,{id:n.id,rank:0,before:[],after:[],pending:0}]));
  const links=edges.map(edge=>{
    const a=boxes.get(edge.from), b=boxes.get(edge.to);
    if(!edge.delayed){a.after.push(b);b.pending++}
    return {edge,a,b};
  });
  const queue=[...boxes.values()].filter(n=>!n.pending);
  for(const a of queue) for(const b of a.after){
    b.rank=Math.max(b.rank,a.rank+1);
    if(!--b.pending) queue.push(b);
  }
  if(queue.length!==nodes.length) throw Error('A feedback path is missing its delay');
  const columns=[];
  function add(n){
    const col=columns[n.rank]??=[];
    n.pos=col.length;
    col.push(n);
  }
  for(const n of boxes.values()){n.after=[];add(n)}
  // Give long wires their own passage through intermediate ranks.
  let returns=0;
  for(const l of links){
    if(l.edge.delayed){l.returnIndex=++returns;continue}
    const path=l.path=[l.a];
    for(let i=l.a.rank+1;i<l.b.rank;i++){
      const n={rank:i,before:[],after:[]};
      add(n);path.push(n);
    }
    path.push(l.b);
    for(let i=1;i<path.length;i++){
      path[i-1].after.push(path[i]);
      path[i].before.push(path[i-1]);
    }
  }
  for(let pass=0;pass<4;pass++){
    const order=pass%2?[...columns].reverse():columns;
    for(const col of order){
      for(const n of col){
        const peers=pass%2?n.after:n.before;
        n.mid=peers.length?peers.reduce((sum,k)=>sum+k.pos,0)/peers.length:n.pos;
      }
      col.sort((a,b)=>a.mid-b.mid);
      col.forEach((n,j)=>n.pos=j);
    }
  }
  const pad=vertical?(returns?16:10):21, gap=vertical?8:14;
  const boxW=vertical?clamp(Math.floor((width-2*pad-2*gap)/3),82,128):clamp(Math.floor(width/columns.length)-58,114,154);
  const boxH=ports?110:vertical?44:49, length=vertical?boxH:boxW;
  const stride=vertical?boxH+33:clamp((width-pad*2-boxW)/Math.max(1,columns.length-1),boxW+46,boxW+88);
  if(ports) for(const node of nodes){
    const rowWidth=pins=>Math.max(0,...Object.keys(pins).map(k=>32+k.length*7))*Object.keys(pins).length;
    boxes.get(node.id).portWidth=Math.max(152,rowWidth(node.inputs),rowWidth(node.outputs));
  }
  const size=n=>n.id?(vertical?n.portWidth||boxW:boxH):5;
  const sizes=columns.map(col=>col.reduce((a,n)=>a+size(n)+gap,0)-gap);
  const across=Math.max(...sizes), along=(columns.length-1)*stride+length;
  const extra=returns?returns*13+12:0;
  const w=Math.ceil(Math.max(width,(vertical?across+extra:along)+2*pad));
  const h=Math.ceil((vertical?along:across+extra)+pad*2);
  const start=vertical?pad:(w-along)/2;
  for(const [i,col] of columns.entries()){
    let p=vertical?(w-extra-sizes[i])/2:(h-extra-sizes[i])/2;
    for(const n of col){
      n.u=start+i*stride+length/2;
      n.v=p+size(n)/2;
      n.x=vertical?n.v:n.u;n.y=vertical?n.u:n.v;
      p+=size(n)+gap;
    }
  }
  const xy=(u,v)=>vertical?v+','+u:u+','+v;
  // Keep arrowheads distinct when several layers converge on the same input.
  for(const [side,at] of [['a','v0'],['b','v1']]){
    const groups=new Map();
    for(const l of links){
      if(!groups.has(l[side])) groups.set(l[side],[]);
      groups.get(l[side]).push(l);
    }
    for(const [box,group] of groups){
      if(ports){
        const node=nodes.find(n=>n.id===box.id);
        const pins=Object.keys(side==='a'?node.outputs:node.inputs);
        for(const l of group){
          const index=pins.indexOf(side==='a'?l.edge.fromPort:l.edge.toPort);
          l[at]=box.v+((index+.5)/pins.length-.5)*size(box);
        }
        continue;
      }
      const peer=l=>l.edge.delayed?Infinity:l.path.at(side==='a'?1:-2).v;
      group.sort((a,b)=>peer(a)-peer(b));
      const span=Math.min(size(box)-14,(group.length-1)*15);
      group.forEach((l,i)=>l[at]=box.v-span/2+span*i/Math.max(1,group.length-1));
    }
  }
  for(const l of links){
    const {a,b,v0,v1}=l;
    const first=a.u+length/2,last=b.u-length/2-3;
    l.d='M'+xy(first,v0);
    if(l.edge.delayed){
      const lane=(vertical?w:h)-pad-l.returnIndex*13+7;
      const exit=first+12, entry=last-10;
      l.d+=' L'+xy(exit,v0)+' L'+xy(exit,lane)+' L'+xy(entry,lane)+' L'+xy(entry,v1)+' L'+xy(last,v1);
      continue;
    }
    let prev=first;
    for(let i=1;i<l.path.length;i++){
      const n=l.path[i],end=n===b?last:n.u-length/2;
      const mid=(prev+end)/2;
      const v=n===b?v1:n.v;
      l.d+=' C'+xy(mid,i===1?v0:l.path[i-1].v)+' '+xy(mid,v)+' '+xy(end,v);
      if(n!==b){prev=n.u+length/2;l.d+=' L'+xy(prev,n.v)}
    }
  }
  return {w,h,boxes,links,boxW,boxH};
}
const mapRows=[
  ['MIDI sources','APC keys, Steps and the MIDI patch','MIDI in · choose the source, then Link'],
  ['MIDI sinks','Rows 2–3 · parallel generators and MIDI outputs','MIDI out · layer switches and external ports'],
  ['MIDI effects','Row 5 · first four pads','MIDI FX · bypass, order, presets and pitch'],
  ['Audio sources','Active generators and the Audio patch','Audio in · mix an input or a delayed return'],
  ['Audio sinks','Audio patch · choose a destination','Audio out · send the mix through a cable chain'],
  ['Audio effects','Row 5 · last four pads','Audio FX · bypass, order, presets and cutoff'],
  ['Note limit','Row 4 · one to eight notes','Voices · layers and note limit'],
  ['Shared channels','Audio patch · first four shortcuts','TDM · MIDI or audio, transmit or receive']
];
function moduleGuide(){
  return '<table><thead><tr><th>Musical role</th><th>A · Play</th><th>B · Edit</th></tr></thead><tbody>'+
    mapRows.map(row=>'<tr>'+row.map(s=>'<td>'+s+'</td>').join('')+'</tr>').join('')+'</tbody></table>'+
    '<p>Both layouts select a logical MIDI channel in row one. Every path can have zero or more effects. A generator converts notes to audio. Analysis goes the other way.</p>'+
    '<h3>Module catalogue · design scope</h3><div class="catalogue"><div class="role-list">'+
    Object.entries(moduleRoles).map(([role,types])=>'<div><b>'+role+'</b>'+
      types.split(' ').map(k=>'<button data-kind="'+k+'">'+moduleTypes[k][0]+'</button>').join('')+'</div>').join('')+'</div>'+
    '<div id="moduleInfo" aria-live="polite">Choose a module to inspect its ports and catalogue references.</div></div>'+
    '<p>Choose a role to find matching modules in Firmware → Inventory. Use Design to connect their ports and Live to watch panel feedback.</p>';
}
function initRouteView(){
  const section=$('routing'),toggleButton=$('graphToggle');
  let whole=true,controls=false,focus='',lastPlan,lastWidth,lastSequence,fit=false;
  section.innerHTML='<div class="route-head"><h2>Signal flow</h2><div class="legend">'+
    '<span class="violet">MIDI</span><span class="mint">Audio</span><span id="cmdKey">Command</span>'+
    '<span id="paramKey">Parameter</span><span id="returnKey">Return</span><span id="switchKey">Switchable</span></div>'+
    '<div class="route-buttons"><div id="rackTools"></div><button data-rack="trace" id="traceFlow">Trace</button><button id="thisSlot"></button><button id="allSlots">Rack</button>'+
    '<button id="controlWires">Controls</button><button id="fitFlow">Fit</button><button id="editRack" class="hot">Edit rack</button></div></div>'+
    '<div id="viewport" tabindex="0" role="region" aria-label="Scroll signal flow"><div id="drawing"></div></div>'+
    '<div id="rackEditor" hidden></div><div id="portInfo"></div><details id="mapping"><summary>Interfaces A and B · Module catalogue</summary>'+moduleGuide()+'</details>';
  const box=$('viewport'),canvas=$('drawing'),info=$('portInfo');
  const colour={midi:'#bc9bff',audio:'#5ee7bd',parameter:'#ffc572',command:'#8dcfff',return:'#ff997c'};
  const pins=obj=>Object.entries(obj).map(([pin,type])=>pin+' ('+type+')').join(', ')||'—';
  $('mapping').onclick=e=>{
    const key=e.target.closest('[data-kind]')?.dataset.kind;
    if(!key) return;
    const [name,inputs,outputs,ids]=moduleTypes[key];
    for(const button of $('mapping').querySelectorAll('[data-kind]'))
      button.setAttribute('aria-pressed',button.dataset.kind===key);
    $('moduleInfo').textContent=name+' · In · '+pins(inputs)+' → Out · '+pins(outputs)+' · '+ids;
    const browse=document.createElement('button');
    browse.textContent='Find in inventory';
    browse.onclick=()=>{$('mapping').open=false;studio.browse(name)};
    $('moduleInfo').append(' ',browse);
  };
  function subtitle(m){
    if(m.kind==='generator') return families[family(m.program)]+' · '+padNumber(m.owner);
    if(m.kind==='midiChannel') return m.limit+' notes';
    if(m.kind==='audioChannel') return 'Audio · '+Math.round(m.level*100)+'%';
    if(m.kind==='sequencer') return (m.armed?'Rec · ':'Pattern ')+patternNames[song.selected[m.owner]];
    if(m.number) return plan.channels.get(m.number).type.toUpperCase()+' · Bus';
    if(m.feedback) return 'Delayed';
    if(m.effect!==undefined) return m.name;
    return {surface:'Controller',midiIn:'MIDI in',midiOut:'MIDI out',audioIn:'Audio in',audioOut:'Audio out'}[m.kind]||m.name;
  }
  function paint(force=false){
    toggleButton.setAttribute('aria-pressed',!section.hidden);
    if(section.hidden||box.hidden) return;
    const width=box.clientWidth;
    const sequence=song.selected.join(',')+plan.parts.map((_,i)=>Number(pattern(i).some(c=>c.length))).join('');
    const editing=studio.active;
    const current=editing?studio.plan:plan;
    if(!force&&current===lastPlan&&width===lastWidth&&sequence===lastSequence) return;
    lastPlan=current;lastWidth=width;lastSequence=sequence;
    const graph=editing?{nodes:[...current.nodes.values()],edges:current.edges}:rackGraph(whole,controls);
    if(editing) focus=studio.selected;
    if(!graph.nodes.some(m=>m.id===focus)) focus='';
    const wireFocus=editing?graph.edges.find(e=>e.id===studio.selected):null;
    const fitVisible=editing?studio.fit:fit;
    $('traceFlow').setAttribute('aria-pressed',studio.trace);
    $('thisSlot').textContent='Slot '+padNumber(slot);
    for(const [id,value] of [['thisSlot',!whole],['allSlots',whole],['controlWires',controls],['fitFlow',fitVisible]])
      $(id).setAttribute('aria-pressed',value);
    for(const [key,type] of [['cmdKey','command'],['paramKey','parameter'],['returnKey','return']]){
      $(key).style.setProperty('--c',colour[type]);
      $(key).hidden=!graph.edges.some(e=>type==='return'?e.delayed:e.type===type);
    }
    if(!graph.nodes.length){
      canvas.removeAttribute('style');
      canvas.innerHTML=editing?'<p>Add a module to start your rack.</p>':'<p>No active routes in this view.</p>';info.replaceChildren();return;
    }
    const {w,h,boxes,links,boxW,boxH}=graphLayout(graph,width,editing&&studio.wiring);
    const scale=fitVisible?Math.min(1,width/w,410/h):1;
    canvas.style.cssText='width:'+w+'px;height:'+h+'px;zoom:'+scale;
    const traced=editing&&!studio.trace?null:focus?traceGraph(graph.edges,[focus]):wireFocus?new Set([wireFocus]):null;
    const lit=new Set([focus]);
    const defs=Object.entries(colour).map(([key,color])=>'<marker id="arrow-'+key+
      '" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="5" markerHeight="5" orient="auto"><path d="M0 0L8 4L0 8Z" fill="'+color+'"/></marker>').join('');
    const lines=links.map(({d,edge:e})=>{
      const key=e.delayed?'return':e.type;
      const dim=traced&&!traced.has(e);
      if(!dim){lit.add(e.from);lit.add(e.to)}
      const wire=e.type==='command'||e.type==='parameter';
      const hit=editing?'<path data-cable="'+e.id+'" d="'+d+'" stroke="transparent" stroke-width="15"><title>'+
        e.fromPort+' → '+e.toPort+' · '+key+'</title></path>':'';
      return '<path d="'+d+'" stroke="'+colour[key]+'" marker-end="url(#arrow-'+key+')" opacity="'+(dim?.2:e.on===false?.42:1)+'"'+
        (wireFocus===e?' stroke-width="3.3"':'')+(e.on===false?' stroke-dasharray="2 6"':wire||e.delayed?' stroke-dasharray="5 4"':'')+
        '><title>'+e.fromPort+' → '+e.toPort+' · '+key+'</title></path>'+hit;
    }).join('');
    const widgets=graph.nodes.map(m=>{
      const {x,y,portWidth}=boxes.get(m.id),nodeW=portWidth||boxW;
      const tone=m.feedback?'return':m.group==='Parameters'?'parameter':m.kind==='generator'?'command':
        Object.values(m.inputs).concat(Object.values(m.outputs)).includes('audio')?'audio':'midi';
      const style='--wire:'+colour[tone]+';left:'+(x-nodeW/2)+'px;top:'+(y-boxH/2)+'px;width:'+nodeW+'px;height:'+boxH+'px';
      const node='<button class="flow-node'+(lit.has(m.id)?'':' faint')+(m.on===false?' bypass':'')+'" data-node="'+m.id+'" aria-pressed="'+(focus===m.id)+
        '" style="'+style+'"><b>'+escapeRack(m.label)+'</b><span>'+escapeRack(editing?studio.subtitle(m):subtitle(m))+'</span></button>';
      if(!editing||!studio.wiring)return node;
      const start=studio.socketStart;
      const source=current.nodes.get(start?.from),sink=current.nodes.get(start?.to);
      const signal=source?.outputs[start.out]||sink?.inputs[start.input];
      const strip=(side,pins)=>'<div class="socketRow">'+Object.entries(pins).map(([pin,type])=>{
        const out=side==='out',match=out?sink:source;
        const chosen=out?source===m&&start.out===pin:sink===m&&start.input===pin;
        const label=m.label+' · '+(out?'Output ':'Input ')+pin+' · '+type;
        return '<button data-rack="socket:'+escapeRack(m.id+':'+side+':'+pin)+'" style="--signal:'+colour[type]+'" title="'+escapeRack(label)+'" aria-label="'+escapeRack(label)+'" aria-pressed="'+chosen+'"'+
          (match?(signal===type?' class="compatible"':' disabled'):'')+'>'+ (out?'↗ ':'↘ ')+escapeRack(pin)+'</button>';
      }).join('')+'</div>';
      return '<div class="patchNode" style="'+style+'">'+strip('in',m.inputs)+node+strip('out',m.outputs)+'</div>';
    }).join('');
    canvas.innerHTML='<svg aria-hidden="true" width="'+w+'" height="'+h+'"><defs>'+defs+
      '</defs><g fill="none" stroke-width="2.1" stroke-linejoin="round">'+lines+'</g></svg>'+widgets;
    if(editing){
      for(const path of canvas.querySelectorAll('path[data-cable]')){
        const edge=current.edges.find(e=>e.id===path.dataset.cable);
        if(!edge?.switchable) continue;
        const p=path.getPointAtLength(path.getTotalLength()/2);
        const ring=document.createElementNS('http://www.w3.org/2000/svg','circle');
        const attrs={cx:p.x,cy:p.y,r:4.5,stroke:colour[edge.type],fill:edge.on?'white':'#10151b','pointer-events':'none'};
        for(const [key,value] of Object.entries(attrs)) ring.setAttribute(key,value);
        path.after(ring);
      }
      return;
    }
    const m=plan.nodes.get(focus);
    if(!m){
      info.textContent=graph.nodes.length+' modules · '+graph.edges.length+' connections · Select a module to trace its path and inspect ports.';
      return;
    }
    const settings=Object.entries(m.params||{}).map(([key,value])=>key+' '+value).join(' · ');
    const ch=plan.channels.get(m.number);
    const bus=ch?'Writer '+(ch.writer===null?'unassigned':sourceName(ch.type,ch.writer))+
      ' · Readers '+(ch.readers.map(k=>targetName(ch.type,k)).join(', ')||'none'):'';
    info.innerHTML='<strong>'+m.label+' · '+m.name+'</strong> <span>In · '+pins(m.inputs)+'</span><span>Out · '+pins(m.outputs)+'</span>'+
      '<span>'+(bus||settings||m.inventory)+'</span><button id="untrace">Clear trace</button>';
    $('untrace').onclick=()=>{focus='';paint(true)};
  }
  function show(){
    section.hidden=false;
    paint(true);
  }
  function toggle(){
    if(section.hidden) show();
    else{section.hidden=true;toggleButton.setAttribute('aria-pressed',false)}
  }
  toggleButton.onclick=()=>{toggle();drawPads()};
  $('editRack').onclick=()=>studio.open(focus);
  $('thisSlot').onclick=()=>{whole=false;focus='';paint(true)};
  $('allSlots').onclick=()=>{whole=true;focus='';paint(true)};
  $('controlWires').onclick=()=>{controls=!controls;paint(true)};
  $('fitFlow').onclick=()=>{if(studio.active) studio.fit=!studio.fit;else fit=!fit;paint(true)};
  canvas.onclick=e=>{
    if(studio.active){
      const id=e.target.closest('[data-node]')?.dataset.node||e.target.closest('[data-cable]')?.dataset.cable;
      if(id) studio.pick(id);
      return;
    }
    const id=e.target.closest('[data-node]')?.dataset.node;
    if(!id) return;
    focus=focus===id?'':id;
    paint(true);
    if(!e.detail) [...canvas.querySelectorAll('button')].find(b=>b.dataset.node===id)?.focus({preventScroll:true});
  };
  new ResizeObserver(()=>paint()).observe(box);
  return {paint,show,toggle,all(){whole=true;focus='';show()}};
}
