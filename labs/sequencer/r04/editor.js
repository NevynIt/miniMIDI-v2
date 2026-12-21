// Two isolated players. Editing always happens at rest. Each comparison starts
// from the same saved bytes and uses the headless player's own sixteenth step.
(async () => {
  const {step, bar, commands, call, Rack, kinds, bindings} = Glasshouse;
  const [composer, player] = await Promise.all([createSequencer(), createSequencer()]);
  const $ = id => document.getElementById(id);
  const number = id => Number($(id).value);
  const titles = {
    tempo:'Tempo', instrument:'Instrument · slot 1', effect:'Effect · slot 1',
    routes:'Route group 1', parameter:'Continuous control', pc:'MIDI Program Change',
    cc:'MIDI CC', on:'Note', off:'Note off', jump:'Jump'
  };
  const names = ['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
  const note = n => names[n%12] + (Math.floor(n/12)-1);
  const pan = n => n ? Math.abs(n/100)+'% '+(n>0?'R':'L') : 'Centre';
  const position = at => [1 + Math.floor(at/bar),1 + Math.floor(at%bar/step),at%step];
  const option = (key,text) => `<option value="${key}">${text}</option>`;
  const describe = e => {
    const {kind,value,target,a,b} = e;
    if (kind==='tempo') return ['Tempo',value/1000+' BPM'];
    if (kind==='instrument' || kind==='effect') return [kind==='effect'?'Effect':'Instrument',bindings[kind][1][value]];
    if (kind==='routes') return ['Routes','Group '+bindings.routes[1][value].name];
    if (kind==='parameter') return [bindings.parameter[target],target===1 ? pan(value) : value/100+'%'];
    if (kind==='jump') return ['Jump','2 → 9'];
    if (kind==='cc') return ['CC '+a, b];
    if (kind==='pc') return ['MIDI PC',a];
    return [kind==='off'?'Note off':'Note on',note(a)];
  };
  let focus = 9, path = 'straight', selected, rows, packed, previous, results;
  function preview(events) {
    return {
      frames:(events.at(-1)?.frame ?? 0) + 48000,
      render(ctx,bus) {
        const monitor = scoreMonitor(ctx,bus);
        for (const e of events) {
          monitor.controls(e.frame, e.instrument, e.pan);
          if (e.status) monitor.send(e.frame, e.track, e.status, e.a, e.b, e.source, e.port);
        }
      }
    };
  }
  LabPreview.bind($('hearStraight'), () => preview(results.straight));
  LabPreview.bind($('hearJump'), () => preview(results.jump));
  function message(text, error=false) {
    $('message').textContent = text;
    $('message').className = error ? 'error' : '';
  }
  function check(s) {
    if (s.result[0] > 1 || s.stats?.[2] || s.clipped) throw Error('Check the values, available space and end of bar 12.');
    return s;
  }
  const edit = cmd => check(call(composer,cmd,1));
  function simulate(hex,jump) {
    const start = check(call(player, 'unpack '+hex));
    const rack = new Rack(start.time[2]);
    for (let i=0; i<192; i++) {
      if (jump && i===16) {
        rack.ingest('seek 128', check(call(player,'seek 128')));
        i = 128;
      }
      rack.ingest('step', check(call(player,'step')));
    }
    return rack.events;
  }
  function chart() {
    // Each change is an actual delivered sample. No line through the skipped bars.
    const x = t => t/bar*60;
    const y = v => 74-46*v/10000;
    let svg = `<rect x="${(focus-1)*60}" width="60" height="130" fill="#ffffff0e" rx="6"/>`;
    for (let i=1;i<12;i++)
      svg += `<path d="M${i*60} 20V126" stroke="#3b5a54" stroke-dasharray="2 5"/>`;
    svg += '<path d="M0 74H720" stroke="#597970"/>';
    for (const [run,color] of [['straight','#d8f78a'],['jump','#ffb586']]) {
      let d = 'M0 74', dots = '', level = 74;
      for (const e of results[run]) {
        if (e.kind==='jump') d += 'H60M480 '+level;
        if (e.kind!=='parameter' || e.target!==1) continue;
        level = y(e.value);
        d += `H${x(e.tick)}V${y(e.value)}`;
        dots += `<circle cx="${x(e.tick)}" cy="${y(e.value)}" r="3" fill="${color}"/>`;
      }
      svg += `<path d="${d}H720" stroke="${color}" fill="none" stroke-width="2.7" ${run==='jump'?'stroke-dasharray="6 6"':''}/>${dots}`;
    }
    $('chart').innerHTML = svg + '<path d="M60 22V10H480V22m-6 -6 6 6 6 -6" stroke="#ffb586" fill="none" stroke-width="2"/>';
  }
  function show() {
    for (const b of $('bars').children) b.setAttribute('aria-pressed', Number(b.textContent)===focus);
    $('through').setAttribute('aria-pressed',path==='straight');
    $('cut').setAttribute('aria-pressed',path==='jump');
    chart();
    for (const run of ['straight','jump']) {
      const current = results[run].filter(e => e.tick < focus*bar).at(-1);
      const label = run==='jump' ? 'Jump' : 'Straight';
      const skipped = run==='jump' && focus>1 && focus<9;
      const title = `<small>${label} · bar ${focus}${skipped?'':' end'}</small>`;
      if (skipped || !current) {
        $(run).innerHTML = title + (skipped ? '<strong>Skipped</strong><p>Next downbeat · 9</p>' : '<strong>No events yet</strong>');
        continue;
      }
      const e = current;
      const inst = bindings.instrument[1][e.instrument] || '—';
      const fx = bindings.effect[1][e.effect] || '—';
      $(run).innerHTML = title + `<strong>${inst} + ${fx}</strong><p>Bus ${e.bus} · ${e.bpm/1000} BPM<br>
        PC ${e.pc??'—'} · CC74 ${e.cc74??'—'}</p><div class="pan" style="--pan:${50+e.pan/200}%"></div>
        <p>${pan(e.pan)} · D3 ${e.heldD3?'held':'clear'}</p>`;
    }
    const here = results[path].filter(e => Math.floor(e.tick/bar)===focus-1);
    $('heading').textContent = 'Bar '+focus+' · delivery order';
    $('trace').innerHTML = here.map(e=>{
      const [action,value] = describe(e);
      const key = (e.track===undefined?'c':'m') + e.id;
      const name = rows.some(r=>r.key===key) ? `<button data-key="${key}">${action}</button>` : action;
      return `<tr><td>${e.frame}</td><td>${e.frame%48}</td><td>${name}</td><td>${value}</td></tr>`;
    }).join('') || '<tr><td colspan="4">No events delivered here.</td></tr>';
    $('trace').closest('.table').scrollTop = 0;
  }
  function readRows(s) {
    const list = s.cues.map(([id,at,k,target,value,duration,endValue,intervals]) =>
      ({id,at,kind:kinds[k],target,value,duration,endValue,intervals,key:'c'+id,rank:k}));
    for (const [id,track,slot,at,gate,status,a,b,source,chance,repeats,every] of s.rows) {
      const kind = {128:'off',144:'on',176:'cc',192:'pc'}[status&240];
      list.push({id,at,gate,track,slot,kind,status,a,b,source,chance,repeats,every,key:'m'+id,rank:5+track});
    }
    // A small rack with deliberately fixed bindings. The C++ player accepts arbitrary tokens.
    if (s.span[0]!==12*bar || !s.span[1] || list.length>320 ||
        list.some(r => !r.kind || r.at>=12*bar ||
           (r.kind==='parameter' && !bindings.parameter[r.target]) ||
           (['instrument','effect','routes'].includes(r.kind) && !bindings[r.kind][r.target]?.[r.value]) ||
           (r.track!=null && (r.slot || ![0,2,5].includes(r.track) ||
             s.patterns[r.track*8][0]!==12*bar || (r.status&15)!==r.track))))
      throw Error('This editor opens 12-bar Glasshouse scores with the supplied bindings.');
    return list.sort((a,b)=>a.at-b.at || a.rank-b.rank || a.id-b.id);
  }
  function refresh(key) {
    const s = edit('state');
    const list = readRows(s);
    const hex = edit('pack').hex;
    const next = {straight:simulate(hex,false), jump:simulate(hex,true)};
    packed = hex;
    rows = list;
    LabPreview.stop();
    results = next;
    $('events').innerHTML = rows.map(r=>{
      const [b,i,off] = position(r.at);
      const [action,value] = describe(r);
      const extra = r.duration ? ' → '+describe({...r,value:r.endValue})[1] : '';
      return option(r.key,`${b}.${i}${off?'+'+off:''} · ${action} · ${value}${extra}`);
    }).join('') + option('new','+ New event');
    $('footer').textContent = `${s.cues.length} cues · ${s.span[2]} timed changes · ${s.rows.length} MIDI rows · ${hex.length/2} bytes · SQC1`;
    select(key);
    show();
  }
  function input(id,label,value,min,max,unit=1) {
    return `<label>${label}<input type="number" id="${id}" required value="${value}" min="${min}" max="${max}" step="${unit}"></label>`;
  }
  function selectField(id,label,opts,value,disabled=false) {
    const choices = Object.entries(opts).map(([v,name])=>option(v,name)).join('');
    return `<label class="wide">${label}<select id="${id}" ${disabled?'disabled':''}>${choices.replace('value="'+value+'"','selected value="'+value+'"')}</select></label>`;
  }
  function fields(r) {
    const k = $('kind').value;
    let html, help;
    if (k==='tempo') {
      html = input('value','BPM',(r.value??120000)/1000,20,300,.001);
      help = 'The next frame advances at this tempo.';
    } else if (['instrument','effect','routes'].includes(k)) {
      const names = k==='routes' ? ['A · Guest A + bus A','B · Guest B + bus B'] : bindings[k][1];
      html = selectField('value','Selection',names,r.value);
      help = k==='routes' ? 'Both cables move together. Held notes receive no extra releases.' :
        'Select an installed program directly. This sends no MIDI.';
    } else if (k==='parameter') {
      html = selectField('target','Control',bindings.parameter,r.target??1) +
        input('value','From (%)',(r.value??0)/100,-100,100,.01) +
        input('end','To (%)',(r.endValue??0)/100,-100,100,.01) +
        input('duration','Length (ticks)',r.duration??0,0,12*bar-1) +
        input('intervals','Intervals',r.intervals??0,0,511);
      help = 'One bar is 11,520,000 ticks. Use 0 length and 0 intervals for a single value. Pan runs from −100% left to +100% right.';
    } else {
      html = selectField('track','Track',{0:'0 · Keys',2:'2 · Bass',5:'5 · Bell'},r.track??0,!!r.id);
      if (k==='pc') html += input('a','Program',r.a??7,0,127);
      if (k==='cc') html += input('a','Controller',r.a??74,0,127) + input('b','Value',r.b??64,0,127);
      if (k==='on' || k==='off')
        html += input('a','Key',r.a??69,0,127) + input('b','Velocity',r.b??(k==='on'?96:0),k==='on'?1:0,127);
      if (k==='on') html += input('gate','Gate (ticks)',r.gate??step,0,12*bar);
      help = k==='pc' ? 'Routed MIDI. The guest receives this program number. Slot 1 keeps its direct selection.' :
        '720,000 ticks per sixteenth. A zero gate leaves the release to a separate event.';
    }
    $('fields').innerHTML = html;
    $('help').textContent = help;
  }
  function select(key) {
    const r = rows.find(row=>row.key===key) || {at:(focus-1)*bar,kind:'parameter',key:'new'};
    selected = r;
    $('events').value = r.key;
    $('kind').value = r.kind;
    $('kind').disabled = !!r.id;
    [$('bar').value,$('sixteenth').value,$('offset').value] = position(r.at);
    $('apply').textContent = r.id?'Apply edit':'Add to score';
    $('remove').disabled = !r.id;
    $('undo').disabled = !previous;
    fields(r);
  }
  function change(action,feedback) {
    const saved = {hex:packed,key:selected.key,focus};
    const undo = previous;
    try {
      previous = saved;
      refresh(action());
      message(feedback);
    } catch (error) {
      focus = saved.focus;
      previous = undo;
      edit('unpack '+saved.hex);
      message(error.message,true);
    }
  }
  $('events').onchange = e=>select(e.target.value);
  $('kind').innerHTML = Object.entries(titles).filter(([k])=>k!=='jump').map(([k,v])=>option(k,v)).join('');
  $('kind').onchange = ()=>fields({});
  $('bars').innerHTML = Array.from({length:12},(_,i)=>`<button aria-label="Bar ${i+1}">${i+1}</button>`).join('');
  $('bars').onclick = e=>{
    if (e.target.tagName==='BUTTON') { focus=Number(e.target.textContent); show(); }
  };
  $('through').onclick = ()=>{path='straight'; show();};
  $('cut').onclick = ()=>{path='jump'; show();};
  $('trace').onclick = e=>{
    if (e.target.dataset.key) {select(e.target.dataset.key); $('events').focus();}
  };
  $('add').onclick = ()=>{select('new'); $('kind').focus();};
  $('remove').onclick = ()=>change(()=>{
    edit((selected.key[0]==='c'?'uncue ':'erase ')+selected.id);
    return 'new';
  },'Event deleted. Both paths updated.');
  $('edit').onsubmit = e=>{
    e.preventDefault();
    change(()=>{
      const k = $('kind').value, id = selected.id || 0;
      const at = (number('bar')-1)*bar + (number('sixteenth')-1)*step + number('offset');
      let cmd, prefix;
      if (kinds.includes(k)) {
        const target = k==='parameter'?number('target'):k==='tempo'?0:1;
        const value = Math.round(number('value')*(k==='parameter'?100:k==='tempo'?1000:1));
        cmd = ['cue',id,at,kinds.indexOf(k),target,value];
        if (k==='parameter' && (number('duration') || number('intervals')))
          cmd.push(number('duration'),Math.round(number('end')*100),number('intervals'));
        prefix = 'c';
      } else {
        const tr = number('track');
        const status = {on:144,off:128,pc:192,cc:176}[k]+tr;
        cmd = [id?'edit':'put',id||tr,0,at,k==='on'?number('gate'):0,status,number('a'),
               k==='pc'?0:number('b'),selected.source??0,selected.chance??100,
               selected.repeats??1,selected.every??1];
        prefix = 'm';
      }
      const result = edit(cmd.join(' '));
      return prefix + (id || result.result[1]);
    },'Score updated. Both paths ran again.');
  };
  $('undo').onclick = ()=>{
    const old = previous;
    change(()=>{edit('unpack '+old.hex); focus=old.focus; previous=null; return old.key;},'Last change undone.');
  };
  const original = ()=>{for (const cmd of commands) edit(cmd); return 'c6';};
  $('reset').onclick = ()=>change(()=>{focus=9;return original();},'Original score restored.');
  $('open').onclick = ()=>$('file').click();
  $('file').onchange = async e=>{
    const f = e.target.files[0];
    e.target.value = '';
    if (!f) return;
    if (f.size>38488 || !f.size) return message('Invalid score size.',true);
    try {
      const bytes = new Uint8Array(await f.arrayBuffer());
      const hex = Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('');
      change(()=>{edit('unpack '+hex);return 'c6';},'Local score loaded.');
    } catch { message('Could not read the file.',true); }
  };
  $('save').onclick = ()=>{
    const bytes = Uint8Array.from(packed.match(/../g),b=>parseInt(b,16));
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([bytes],{type:'application/octet-stream'}));
    a.download='Glasshouse.sqc';
    a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  };
  refresh(original());
  message('Try reversing the pan fade. Set From to 80 and To to −80.');
  document.body.dataset.ready='true';
})().catch(error=>{document.getElementById('message').textContent=error.message; throw error;});
