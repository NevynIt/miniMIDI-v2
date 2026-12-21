// Compare the saved stream with a separate uninterrupted R03 seek. The roll
// visualizes key spans observed by the C++ receiver, including both open edges.
(async () => {
  const {call,project,csv,restore,sources}=Afterimage;
  const engine=await createHistory();
  const $=id=>document.getElementById(id);
  const run=command=>{
    const s=call(engine,command);
    if (s.error) throw Error('Invalid event or file. The previous take is intact.');
    return s;
  };
  const names=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
  const note=k=>names[k%12]+(Math.floor(k/12)-1);
  const colors=['#d8fb83','#90d8ff','#ffad77','#e6a3fa'];
  const kind=r=>r[4]===-1?({128:'Release',144:'Note',176:'CC',192:'Program'})[r[9]&240]:
      ['Tempo','Instrument','Effect','Group','Parameter'][r[4]];
  const title=r=>{
    const k=kind(r);
    if (k==='CC') return 'CC'+r[10]+' · '+r[11];
    if (k==='Note'||k==='Release') return k+' '+note(r[10])+' · '+r[11];
    if (k==='Program') return 'MIDI PC '+r[10];
    if (k==='Parameter') return (r[5]===1?'Sweep':'Colour')+' · '+r[6]/100+'%';
    if (k==='Tempo') return r[6]/1000+' BPM';
    return k+' · '+({10:'Felt',11:'Glass',20:'Room',21:'Echo',0:'A',1:'B'}[r[6]]??r[6]);
  };
  const fmt=x=>x.toLocaleString('en-US');
  const pan=x=>x ? Math.abs(x/100)+'% '+(x>0?'R':'L') : 'Centre';
  const status=(msg,err=false)=>{
    $('notice').textContent=msg;
    $('notice').className=err?'bad':'';
  };
  const originalJump=run('capture jump 48');
  let s,selected,undo;
  function preview(rows, frames, take) {
    return {frames, render(ctx,bus) {
      const monitor=scoreMonitor(ctx,bus);
      const apply=(at,c)=>monitor.controls(at,c[1],c[8]);
      if (take) {
        apply(0,take.project.controls);
        for (const [,st,a,b,src,tr,port] of take.project.held)
          monitor.send(0,tr,st,a,b,src,port);
      }
      rows.forEach(([,at,,,kind,,,tr,port,st,a,b,src],i)=>{
        if (take) apply(at,take.states[i].controls);
        else if (kind===1) monitor.controls(at,rows[i][6],0);
        if (kind===-1) monitor.send(at,tr,st,a,b,src,port);
      });
    }};
  }
  LabPreview.bind($('hearTake'),()=>preview(s.rows,s.length,s));
  // The actual live jump includes bar one and the spill at the landing.
  // Never apply the saved take's opening snapshot to this separate run.
  LabPreview.bind($('hearJump'),()=>preview(originalJump.reference,originalJump.reference.at(-1)[1]+48000));
  const encode=data=>({project:project(data),take:csv(data.rows)});
  const load=data=>run(restore(data.project,data.take));
  function card(dest,rack) {
    const [tempo,inst,fx,group]=rack.controls;
    $(dest).innerHTML=`<strong>${({10:'Felt',11:'Glass'})[inst]??inst} + ${({20:'Room',21:'Echo'})[fx]??fx}</strong><div>Bus ${group?'B':'A'} · ${tempo/1000} BPM<br>${pan(rack.controls[8])}<br>${rack.held.filter(k=>k[2]===50).length} × D3 held</div>`;
  }
  function draw() {
    const edge=s.length;
    const x=f=>f/edge*1040;
    const y=n=>134-(n-38)*2.51;
    let svg='';
    for (let i=0;i<8;i++) {
      const left=x(s.offsets[i]),right=x(s.offsets[i+1]);
      svg+=`<rect x="${left}" y="0" width="${right-left}" height="216" rx="4" fill="${i%2?'#322e4b':'#292643'}"/>
        <text x="${left+9}" y="23">${i+2}</text>`;
    }
    const selectedRow=s.rows[selected];
    const held=s.project.held.map(k=>({k,id:0}));
    function span({k,id},end) {
      const left=Math.max(0,x(k[0]-s.start));
      const top=y(k[2])+k[4]*6;
      svg+=`<rect x="${left}" y="${top}" rx="3" height="6" width="${Math.max(x(end)-left,4)}" fill="${colors[k[4]]||'white'}" data-id="${id}"><title>${note(k[2])} · ${sources[k[4]]??k[4]}</title></rect>`;
      if (!id) svg+=`<path d="M0 ${top-3}h3v12H0" fill="#fff"/>`;
    }
    let curve;
    const py=p=>182-p*0.0025;
    let last=s.project.controls[8];
    curve='M0 '+py(last);
    let dots='';
    s.rows.forEach((r,i)=>{
      const state=s.states[i], xx=x(r[1]), next=state.controls[8];
      const same=(a,b)=>a.every((v,j)=>v===b[j]);
      for(let j=held.length-1;j>=0;j--) {
        if (!state.held.some(k=>same(held[j].k,k))) span(held.splice(j,1)[0],r[1]);
      }
      if (state.held.length>held.length) held.push({k:state.held.at(-1),id:r[0]});
      if (next!==last) {
        curve+=`H${xx}V${py(next)}`;
        dots+=`<circle cx="${xx}" cy="${py(next)}" r="5" fill="${colors[r[12]]||'white'}" data-id="${r[0]}"/>`;
        last=next;
      }
      if (r[4]>=0 || (r[9]&240)===176)
        svg+=`<rect x="${xx}" y="30" width="3" height="9" fill="${colors[r[12]]||'white'}" data-id="${r[0]}"/>`;
    });
    for (const h of held) span(h,edge);
    svg+=`<path d="M0 182H1040" stroke="#675f82" stroke-dasharray="4 5"/>
      <path d="${curve}H1040" stroke="#ffad77" stroke-width="2.3" fill="none"/>${dots}`;
    if (selectedRow) {
      const xx=x(selectedRow[1]);
      svg+=`<path d="M${xx} 0V216" stroke="white" opacity=".8" stroke-dasharray="4 4" pointer-events="none"/>`;
    }
    $('roll').innerHTML=svg;
    const final=s.states.at(-1)??s.project;
    $('duration').textContent=(s.length/48000).toFixed(1)+' s';
    $('metrics').innerHTML=`<span><b>${s.project.held.length}</b> held in</span><span><b>${s.rows.length}</b> events</span><span><b>${final.held.length}</b> held out</span><span>Pan · ${pan(final.controls[8])}</span>`;
    const arriving=s.rows.findLastIndex(r=>r[1]<=s.offsets[7]);
    card('replay',s.states[arriving]??s.project);
    card('jump',originalJump.live);
  }
  function select(index) {
    selected=index;
    $('events').selectedIndex=index;
    const r=s.rows[index];
    $('apply').disabled=$('remove').disabled=$('frame').disabled=!r;
    $('undo').disabled=!undo;
    draw();
    const numberField=$('numberField');
    numberField.hidden=!r || !['Note','Release','CC'].includes(kind(r));
    $('number').disabled=numberField.hidden;
    $('number').required=!numberField.hidden;
    if (!r) {
      $('field').textContent='';
      $('source').textContent='';
      $('frame').value='';
      $('result').textContent='No deliveries. Undo or recover again.';
      return;
    }
    $('source').textContent=sources[r[12]]??r[12];
    $('frame').max=s.length-1;
    $('frame').value=r[1];
    const k=kind(r);
    $('numberLabel').textContent=k==='CC'?'CC number':'Key';
    $('number').value=r[10];
    const opts={Instrument:{10:'Felt',11:'Glass'},Effect:{20:'Room',21:'Echo'},Group:{0:'A',1:'B'}}[k];
    const value=r[valueIndex(r)];
    $('what').textContent=({CC:'CC value',Note:'Velocity',Release:'Release velocity',Program:'Program number',Parameter:'Value (±10,000)',Tempo:'Milli-BPM'})[k]??k;
    if (opts) {
      $('field').innerHTML='<select id="value">'+Object.entries(opts).map(([v,n])=>`<option value="${v}">${n}</option>`).join('')+'</select>';
      $('value').value=value;
    } else {
      const [min,max]=k==='Tempo'?[20000,300000]:k==='Parameter'?[-10000,10000]:[0,127];
      $('field').innerHTML=`<input id="value" type="number" min="${min}" max="${max}" required value="${value}">`;
    }
    const current=s.states[index].controls;
    $('result').innerHTML=`After this event · <b>${pan(current[8])}</b> · ${s.states[index].held.length} held. `+
        (k==='CC'&&r[10]===1?'Try CC1 at 0. The next sweep point takes over.':k==='Note'||k==='Release'?'The attack and release are separate events.':'Time edits move just this event.');
  }
  const valueIndex=r=>r[4]!==-1?6:(r[9]&240)===192?10:11;
  function show(data,id=23) {
    LabPreview.stop();
    s=data;
    $('events').innerHTML=s.rows.map((r,i)=>`<option value="${i}">${r[0]} · ${title(r)} · ${fmt(r[1])} f</option>`).join('');
    select(s.rows.length?Math.max(0,s.rows.findIndex(r=>r[0]===id)):-1);
  }
  const backup=()=>s?{data:encode(s),id:s.rows[selected]?.[0]}:null;
  function capture() {
    const result=run('capture '+$('mode').value+' 48');
    if (result.status!=='ready') {
      const cause={short:`Only ${result.bars} bars complete.`,missing:'Missing downbeat. '+result.bars+' continuous bars remain.',overwritten:`Overflow. ${result.lost} of ${result.total} events lost.`};
      return status(cause[result.status]+' Previous take kept.',true);
    }
    undo=backup();
    show(result);
    status('Recovered '+result.total+' events. All 8 bars complete.');
  }
  $('legend').innerHTML=sources.map((name,i)=>`<span><i style="background:${colors[i]}"></i>${name}</span>`).join('');
  $('keep').onclick=capture;
  $('events').onchange=e=>select(+e.target.value);
  $('roll').onclick=e=>{
    if (!s.rows.length) return;
    const id=Number(e.target.dataset.id);
    const rect=$('roll').getBoundingClientRect();
    const frame=s.length*(e.clientX-rect.left)/rect.width;
    const nearest=s.rows.reduce((a,b)=>Math.abs(a[1]-frame)<=Math.abs(b[1]-frame)?a:b);
    select(s.rows.findIndex(r=>r[0]===(id||nearest[0])));
  };
  $('edit').onsubmit=e=>{
    e.preventDefault();
    const r=[...s.rows[selected]];
    r[1]=Number($('frame').value);
    if (!$('numberField').hidden) r[10]=Number($('number').value);
    r[valueIndex(r)]=Number($('value').value);
    const next=run('edit '+r.join(' '));
    undo=backup(); show(next,r[0]); status('Edited the saved take.');
  };
  $('remove').onclick=()=>{
    undo=backup();
    show(run('erase '+s.rows[selected][0]),s.rows[selected+1]?.[0]);
    status('Removed one delivery.');
  };
  $('undo').onclick=()=>{
    const old=undo;
    undo=null; show(load(old.data),old.id); status('Last change undone.');
  };
  $('save').onclick=()=>{
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(encode(s),null,2)],{type:'application/json'}));
    a.download='Afterimage.json';
    a.click(); setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  };
  $('open').onclick=()=>$('file').click();
  $('file').onchange=async e=>{
    const file=e.target.files[0]; e.target.value='';
    if(!file) return;
    try {
      if(file.size>65536) throw Error();
      const next=load(JSON.parse(await file.text()));
      undo=backup(); show(next); status('Opened the starting project and take.');
    } catch { status('Could not open this file. Previous take kept.',true); }
  };
  capture();
  document.body.dataset.ready='true';
})().catch(err=>{document.getElementById('notice').textContent=err.message; throw err;});
