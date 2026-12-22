;(() => {
  const root=document.querySelector('#wrap');
  const q=s=>root.querySelector(s), qa=s=>Array.from(root.querySelectorAll(s));
  const fields={};
  for (const e of qa('[name]')) fields[e.name]=e;
  const piano=q('.piano'), inputs=q('#wi'), slots=q('#wslot'), outputs=q('#wout');
  const cards=[q('#wleft'),q('#wright')], scales=[q('#wlower'),q('#wupper')];
  const show=text=>q('output').textContent=text;
  const pressed=(e,on)=>e.setAttribute('aria-pressed',String(!!on));
  const noteName=n=>'C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ')[n%12]+(Math.floor(n/12)-1);
  const routes=new Map(), locked=new Map();
  let p,wrap,key,access,port,opening,deviceId,deviceName,hold=false,dirty=false;

  for (const select of [fields.lower,fields.upper])
    parts.forEach((name,i)=>select.add(new Option(name,i)));
  for (let i=2;i<=15;i++) slots.add(new Option(i,i));
  PianoWrap.pages.forEach((name,i)=>q('#wpage').add(new Option(name,i)));
  scales.forEach((select,index)=>{
    select.add(new Option('Chromatic',-1));
    PianoWrap.scales.forEach((name,i)=>select.add(new Option(name,i)));
    select.onchange=()=>{
      p.scales[index]=+select.value;
      paint();
      show(select.selectedOptions[0].text);
    };
  });

  function save() {
    if (!dirty) return;
    dirty=false;
    try { localStorage.setItem(key,JSON.stringify({...p,presets:[...wrap.presets]})); }
    catch { show('Local storage unavailable · changes only last this session'); }
  }
  function selected(label) {
    const h=wrap.hand, i=Number(label.split(' ')[1])-1;
    if (label==='Arp') return p.arpOn[h];
    if (label.startsWith('Arp ')) return p.arpSlot[h]===i;
    if (label.startsWith('Beat ')) return wrap.running.has(i);
    if (label==='Drums') return wrap.drumming;
    if (label==='Click') return wrap.click;
    if (label==='Lower' || label==='Upper') return label.toLowerCase()===wrap.part;
    if (label.startsWith('Preset ')) return wrap.presets.has(label);
    if (label.startsWith('Time ')) return p.meters.includes(PianoWrap.meters.indexOf(label.slice(5)));
    if (label.startsWith('BPM ')) return p.tempo===i+1;
    if (label.startsWith('Accent ')) return p.meters.some(m=>p.accents[m]&(1<<i));
    if (label.startsWith('Value ')) {
      if (wrap.choosing) return i+1===p.scales[h];
      if (wrap.find('Output')) return i+1===p.outputs[h];
      if (wrap.find('Channel')) return i+1===p.channels[h];
      if (wrap.find('Bank low')) return i+1===(p.banks[h]&15);
      if (wrap.find('Bank high')) return i+1===((p.banks[h]>>4)&15);
    }
    return false;
  }
  function keyLabel(b) {
    const n=+b.value, role=wrap.editing?wrap.role(n):'', note=noteName(n);
    const shift=wrap.accidental(n), marked=selected(role);
    let text=role || (shift ? note[0]+(shift>0?'♯':'♭')+note.slice(1) : note);
    const program=n<p.split?p.lower:p.upper;
    let lamp=role?'#ff936b':shift?'#ffda38':colors[wrap.track(program)];
    if (role.startsWith('Value ') && wrap.choosing) text=PianoWrap.scales[+role.slice(6)];
    if (!role && wrap.kitMode) {
      const drum=wrap.drumKey(n);
      text=PianoWrap.drums[drum-27] || '—';
      lamp=text==='—'?'transparent':colors[drum%8];
    }
    if (marked) { text='✓ '+text; lamp='#ffda38'; }
    if (wrap.capture && wrap.capture.press.label===role) lamp='#ff3758';
    if (b.firstChild.textContent!==text) b.firstChild.textContent=text;
    b.title=n+' · '+note+' · '+text;
    b.setAttribute('aria-label',b.title);
    b.classList.toggle('split',n===p.split);
    b.style.setProperty('--lamp',p.lights?lamp:'transparent');
  }
  function paint() {
    dirty=true;
    pressed(q('#wl'),wrap.active);
    q('#wl').textContent=wrap.active?'Commands · '+wrap.part:'Commands';
    pressed(q('#ws'),wrap.sustained);
    q('#wpage').hidden=!wrap.short;
    q('#wpage').value=wrap.page;
    q('#wrecall').disabled=!p.savedPulse;
    q('#wtime').textContent=p.tempo+' BPM · '+p.meters.map(i=>PianoWrap.meters[i]+' '+wrap.accentText(i)).join(' + ');
    const steps=q('#wsteps');
    if (steps.children.length!==wrap.bar) steps.innerHTML='<i></i>'.repeat(wrap.bar);
    cards.forEach((card,h)=>{
      const program=h?p.upper:p.lower, out=p.outputs[h];
      const route=(routes.has(out)?'Out ':'Sim ')+out+' · Ch '+(p.channels[h]+1);
      card.style.setProperty('--tone',colors[wrap.track(program)]);
      pressed(card,h===wrap.hand);
      card.querySelector('small').textContent=(h?'Upper':'Lower')+' · '+(h ? noteName(p.split)+'–'+noteName(p.first+p.count-1) : noteName(p.first)+'–'+noteName(p.split-1));
      card.querySelector('strong').textContent=out>=2?route:out===1?'Drums':wrap.voice(program);
      card.querySelector('span').textContent='P'+program+' · Bank '+p.banks[h]+' · '+(p.transpose[h]>0?'+':'')+p.transpose[h]+' st · '+
        (PianoWrap.scales[p.scales[h]]||'Chromatic')+(p.arpOn[h]?' · Arp '+(p.arpSlot[h]+1):'');
      scales[h].value=p.scales[h];
    });
    q('#wguide').textContent=wrap.capture?'Recording · release the pattern key to finish':
      wrap.kitMode?'GM drums · tap Drums to return to the split':
      wrap.active?(wrap.short?'Page '+(wrap.page+1)+' · '+PianoWrap.pages[wrap.page]+' · use key 5 to turn pages':
      'C3–B4 stay playable. Hold a selector and tap a value. Use Hold next for one pointer.'):
      'Play the split or turn on Commands to edit. Swipe the keyboard to move across octaves.';
    for (const [name,e] of Object.entries(fields)) {
      if (document.activeElement===e && e.type==='number') continue;
      e[e.type==='checkbox'?'checked':'value']=(name==='lower'||name==='upper')?wrap.track(p[name]):p[name];
    }
    ['sustain','modifier','middle','recordPedal'].forEach((name,i)=>{
      fields[name].disabled=p.pedals<=Math.min(i,2);
    });
    for (const b of qa('[data-cmd]')) {
      const label=wrap.panelLabel(b.dataset.cmd);
      b.textContent=label.includes(' ')?label.split(' ')[1]:label;
      b.setAttribute('aria-label',label);
      pressed(b,selected(label) || wrap.find(label));
      b.classList.toggle('rec',!!wrap.capture && wrap.capture.press.label===label);
      b.classList.toggle('locked',locked.has(b));
    }
    for (const b of piano.children) keyLabel(b);
  }
  function flash(n) {
    const b=piano.children[n-p.first];
    if (!b) return;
    b.classList.add('flash');
    clearTimeout(b.fade);
    b.fade=setTimeout(()=>b.classList.remove('flash'),90);
  }
  function emit(type,a,b,c) {
    if (type==='change') paint();
    if (type==='message') show(a);
    if (type==='note') midi(3,16+a,b,c);
    if (type==='transport') pulse(a);
    if (type==='sustain') {
      midi(3,24,64,a);
      pressed(q('#ws'),a);
    }
    if (type==='step') {
      const steps=q('#wsteps').children;
      for (let i=0;i<steps.length;i++) steps[i].classList.toggle('current',i===a);
    }
    if (type==='pulse') flash(a);
    if (type==='flash' && wrap.kitMode) flash(a+p.first-(wrap.short?p.drumBase-2:21));
    if (type==='midi') {
      const dest=routes.get(a);
      let label='Monitor';
      if (dest) {
        try { dest.send(b); label=dest.name; }
        catch { label='Send failed'; }
      }
      q('#wmonitor').textContent=label+' · out '+a+' · '+b.map(x=>x.toString(16).padStart(2,'0')).join(' ').toUpperCase();
    }
  }

  function play(status,n,v,source) {
    if ((status&240)===176 && (n===120 || n===123)) return window.wrapReset();
    wrap.input(status,n,v,source);
    const b=piano.children[n-p.first];
    if (b && (status&240)!==176)
      b.classList.toggle('hit',[...wrap.held.values()].some(x=>x.n===n));
  }
  // Monitor input contacts, independently of transposition, touch and the
  // sequencer. Nothing in this layer synthesizes a second MIDI message.
  const contacts=new Map(), overview=new Map(), downPedals=new Set();
  const pedals=['sustain','modifier','middle'];
  const status=text=>q('#wmstatus').textContent=text;
  function drawKeyboard() {
    const svg=q('#wscope');
    svg.textContent='';
    overview.clear();
    let x=0;
    for (const b of piano.children) {
      const sharp=b.classList.contains('sharp');
      const rect=document.createElementNS(svg.namespaceURI,'rect');
      const n=+b.value;
      rect.setAttribute('data-note',n);
      rect.setAttribute('x',sharp?x-3:x);
      rect.setAttribute('width',sharp?6:9.5);
      rect.setAttribute('height',sharp?29:48);
      if (sharp) rect.classList.add('sharp');
      else x+=10;
      overview.set(n,rect);
    }
    for (const sharp of [false,true]) for (const rect of overview.values())
      if (rect.classList.contains('sharp')===sharp) svg.appendChild(rect);
    svg.setAttribute('viewBox','-3 0 '+(x+6)+' 48');
    pedals.forEach((name,i)=>q('#w'+name).hidden=i>=p.pedals);
    clearMirror();
  }
  function reflect(notes) {
    const states=new Map();
    for (const contact of contacts.values()) {
      if (states.get(contact.n)!=='held') states.set(contact.n,contact.state);
    }
    for (const n of notes) {
      for (const el of [overview.get(n),piano.children[n-p.first]]) {
        if (!el) continue;
        if (states.has(n)) el.setAttribute('data-midi',states.get(n));
        else el.removeAttribute('data-midi');
      }
    }
    const names=[...states.keys()].sort((a,b)=>a-b).map(noteName);
    q('#wplayed').textContent=names.join('  ') || 'Ready for MIDI';
  }
  function clearMirror() {
    const notes=new Set([...contacts.values()].map(x=>x.n));
    contacts.clear();
    downPedals.clear();
    reflect(notes);
    q('#wstrike').textContent='';
    for (const name of pedals) q('#w'+name).classList.remove('on');
  }
  window.wrapInput=(s,n,v)=>{
    if (document.hidden || (native && !p.enabled)) return;
    const kind=s&240, ch=s&15, id=ch*128+n;
    if (![128,144,176].includes(kind) || n==null || v==null) return;
    if (kind===176 && (n===120 || n===123)) return window.wrapReset();
    if (p.enabled) play(s,n,v,0);
    if (kind===176) {
      const pedal=pedals.find((name,i)=>i<p.pedals && p[name]===n);
      if (!pedal) return;
      if (v>=64) downPedals.add(pedal);
      else downPedals.delete(pedal);
      q('#w'+pedal).classList.toggle('on',v>=64);
      if (pedal==='sustain' && v<64) {
        const released=new Set();
        for (const [k,c] of contacts) if (c.state==='sustain') {
          released.add(c.n);
          contacts.delete(k);
        }
        reflect(released);
      }
      return;
    }
    if (kind===144 && v>0) {
      const press=p.enabled && wrap.held.get(id);
      contacts.set(id,{n,state:'held',command:!!(press && press.label)});
      q('#wstrike').textContent=noteName(n)+' · Ch '+(ch+1)+' · Vel '+v+
        (overview.has(n)?'':' · Outside range');
    } else {
      const contact=contacts.get(id);
      if (contact && !contact.command && downPedals.has('sustain')) contact.state='sustain';
      else contacts.delete(id);
    }
    reflect([n]);
  };
  window.wrapReset=()=>{
    hold=false;
    pressed(q('#wh'),false);
    locked.clear();
    wrap.reset();
    clearMirror();
    for (const b of qa('.hit,.locked,.current,.flash')) b.classList.remove('hit','locked','current','flash');
    show('Released · play the split or turn on Commands.');
    save();
  };
  window.addEventListener('blur',window.wrapReset);
  window.addEventListener('pagehide',window.wrapReset);
  document.addEventListener('visibilitychange',()=>{ if (document.hidden) window.wrapReset(); });
  for (const btn of document.querySelectorAll('#stop,#demo,#panic,#sound,nav button'))
    btn.addEventListener('click',window.wrapReset,true);
  q('#wr').onclick=window.wrapReset;
  q('#wl').onclick=()=>wrap.modifier(!wrap.latched);
  q('#wh').onclick=()=>{hold=!hold; pressed(q('#wh'),hold);};
  q('#ws').onclick=()=>wrap.sustain(!wrap.sustained);
  q('#wrecall').onclick=()=>{Object.assign(p,JSON.parse(JSON.stringify(p.savedPulse))); paint();};
  q('#wpage').onchange=e=>{wrap.page=+e.target.value; wrap.latched=true; paint();};

  // Pointer capture, keyboard and one-pointer holds all send paired events.
  function bind(b,send) {
    let owner=null;
    const start=id=>{
      if (locked.has(b)) {
        const release=locked.get(b);
        locked.delete(b);
        b.classList.remove('locked');
        release();
      } else if (owner===null) {
        const latch=hold;
        const source=latch?1:id;
        if (latch) {
          hold=false;
          pressed(q('#wh'),false);
          locked.set(b,()=>send(false,source));
          b.classList.add('locked');
        } else owner=id;
        send(true,source);
      }
    };
    const stop=id=>{if(owner===id) {owner=null; send(false,id);}};
    b.onpointerdown=e=>{
      if (e.button!==0) return;
      b.setPointerCapture(e.pointerId);
      start(e.pointerId+2);
    };
    b.onlostpointercapture=e=>stop(e.pointerId+2);
    b.onkeydown=e=>{
      if (e.key===' ' || e.key==='Enter') {e.preventDefault(); if(!e.repeat) start(2);}
    };
    b.onkeyup=e=>{if(e.key===' ' || e.key==='Enter') stop(2);};
    b.onblur=()=>stop(2);
    b.onclick=e=>{if(!e.detail){start(2);stop(2);}};
    b.oncontextmenu=e=>e.preventDefault();
  }
  cards.forEach((b,h)=>b.onclick=()=>{
    const label=h?'Upper':'Lower';
    wrap.control(label,true);wrap.control(label,false);
  });
  for (const b of qa('[data-cmd]')) {
    bind(b,down=>wrap.control(b.dataset.cmd,down));
  }
  function jump(i) {
    const rail=piano.parentElement;
    const n=wrap.short?[0,p.split-p.first,p.count-7,p.count-1][i]:[0,39,62,87][i];
    const b=piano.children[n];
    if (b) rail.scrollLeft=b.offsetLeft-rail.clientWidth/2+30;
  }
  for(const b of qa('[data-jump]')) b.onclick=()=>{
    const i=+b.dataset.jump;
    if (i!==1) {
      if(wrap.short) wrap.page=[3,0,0,2][i];
      wrap.modifier(true);
    }
    jump(i);
  };
  function layout() {
    p.first=Math.min(p.first,128-p.count);
    fields.first.max=128-p.count;
    fields.split.min=p.first+1;
    fields.split.max=p.first+p.count-1;
    if(p.split<=p.first || p.split>=p.first+p.count) p.split=p.first+Math.floor(p.count/2);
    piano.textContent='';
    for(let n=p.first;n<p.first+p.count;n++) {
      const b=document.createElement('button');
      b.value=n;
      b.append(document.createElement('span'));
      if([1,3,6,8,10].includes(n%12)) b.className='sharp';
      bind(b,(down,id)=>play(down?144:128,n,down?102:0,id));
      piano.append(b);
    }
    drawKeyboard();
    paint();
    requestAnimationFrame(()=>jump(1));
  }

  function route() {
    if (native) Pocket.wrap(!!deviceId && !!p.enabled);
    q('#wplay').hidden=!deviceId;
    q('#wmirror').hidden=!deviceId || (native && !p.enabled);
    if (deviceId) status(native ? deviceName : p.enabled?'Live MIDI':'Mirror only');
    else status(access?'Select a MIDI input':'Play on screen or connect a keyboard.');
  }
  function loadProfile(name) {
    if (wrap) window.wrapReset();
    key='p85.v1.'+(name?'name.'+name:deviceId?(native?'usb.':'web.')+deviceId:'touch');
    p={first:21,count:88,pedals:2,sustain:64,modifier:67,middle:66,enabled:!!port,lights:false,recordPedal:false};
    try { Object.assign(p,JSON.parse(localStorage.getItem(key))); } catch {}
    fields.enabled.disabled=!deviceId;
    q('#wd').textContent=deviceId?deviceName+' · '+deviceId:'Touch keyboard · settings saved locally';
    wrap=new PianoWrap(p,emit);
    show('Try a bass note below C4 and a melody above it.');
    layout();
    route();
  }
  window.wrapDevice=(id,name)=>{
    deviceId=id;
    deviceName=name;
    q('#wname').value='';
    loadProfile('');
  };
  q('#wprofile').onclick=()=>loadProfile(q('#wname').value.trim());
  root.onchange=({target:e})=>{
    if(!e.name) return;
    if(e.type!=='checkbox' && (!e.value || !e.validity.valid)) { e.value=p[e.name]; return; }
    const value=e.type==='checkbox'?e.checked:+e.value;
    if(['first','count','pedals','modifier','middle','sustain','enabled'].includes(e.name))
      window.wrapReset();
    const before=p[e.name];
    p[e.name]=value;
    if(new Set([p.sustain,p.modifier,p.middle].slice(0,p.pedals)).size<p.pedals) {
      p[e.name]=before;
      e.value=before;
      show('Choose different pedal CCs.');
    }
    if(['first','count','pedals'].includes(e.name)) {wrap.page=0; layout();}
    else paint();
    if(e.name==='enabled') route();
    save();
  };
  function detach() {
    opening=null;
    const old=port;
    port=null;
    if (old) {
      old.onmidimessage=null;
      if (old.close) old.close().catch(()=>{});
    }
    if (deviceId) window.wrapDevice();
  }
  inputs.onchange=async()=>{
    const next=access.inputs.get(inputs.value);
    detach();
    if (!next) return;
    const request={device:next};
    opening=request;
    status('Opening keyboard…');
    try {
      if (next.open) await next.open();
    } catch {
      if (opening===request) {
        opening=null;
        inputs.value='';
        status('Could not open this input. Choose another keyboard or reconnect it.');
      }
      return;
    }
    if (opening!==request || next.state!=='connected') {
      if (opening===request) {
        opening=null;
        inputs.value='';
        status('Keyboard disconnected');
      }
      if (next!==port && (!opening || opening.device!==next) && next.close) next.close().catch(()=>{});
      return;
    }
    opening=null;
    port=next;
    window.wrapDevice(next.id,next.name || next.id);
    next.onmidimessage=e=>{if(port===next) window.wrapInput(...e.data);};
  };
  slots.onchange=()=>{
    const dest=routes.get(+slots.value);
    outputs.value=dest?dest.id:'';
  };
  outputs.onchange=()=>{
    window.wrapReset();
    if (outputs.value) {
      for (const [slot,dest] of routes) if (dest.id===outputs.value) routes.delete(slot);
      routes.set(+slots.value,access.outputs.get(outputs.value));
    }
    else routes.delete(+slots.value);
    paint();
  };
  function scan(suggest=false) {
    inputs.textContent=outputs.textContent='';
    inputs.add(new Option('Touch only',''));
    outputs.add(new Option('Monitor only',''));
    if (!access) return;
    const devices=[...access.inputs.values()].filter(d=>d.state==='connected');
    for (const device of devices) {
      const name=device.name || device.id;
      const duplicate=devices.some(d=>d!==device && d.name===name);
      inputs.add(new Option(duplicate?name+' · '+device.id:name,device.id));
    }
    const current=opening?opening.device:port;
    if (current && devices.includes(current)) inputs.value=current.id;
    else if (current) {
      detach();
      status('Keyboard disconnected · notes released');
    } else if (suggest && devices.length===1) {
      inputs.value=devices[0].id;
      inputs.onchange();
    } else status(devices.length?'Choose your keyboard':'Waiting for a MIDI keyboard…');
    for(const [slot,dest] of routes) if(dest.state!=='connected') {
      window.wrapReset();
      routes.delete(slot);
      paint();
      show('MIDI output disconnected · now monitoring only');
    }
    for(const dest of access.outputs.values())
      if(dest.state==='connected') outputs.add(new Option(dest.name,dest.id));
    slots.onchange();
  }
  q('#wm').onclick=async()=>{
    if (access) {
      access.onstatechange=null;
      access=null;
      window.wrapReset();
      detach();
      routes.clear();
      inputs.hidden=true;
      q('#wm').textContent='Connect MIDI';
      scan();
      paint();
      status('MIDI disconnected');
      return;
    }
    if (!navigator.requestMIDIAccess) {
      status('Web MIDI needs Chrome or Edge over HTTPS or localhost.');
      return;
    }
    q('#wm').disabled=true;
    try {
      access=await navigator.requestMIDIAccess({sysex:false});
      access.onstatechange=()=>scan();
      inputs.hidden=false;
      q('#wm').textContent='Disconnect MIDI';
      scan(true);
    } catch { status('MIDI unavailable. Check site permissions and try again.'); }
    finally { q('#wm').disabled=false; }
  };
  q('#wm').hidden=native;
  scan();
  window.wrapDevice();
  setInterval(()=>{if(wrap.held.size || wrap.next!==null || wrap.click || wrap.running.size || wrap.taps.size) wrap.advance();},10);
  setInterval(save,300);
})();
