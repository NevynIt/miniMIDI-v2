;(() => {
  const root = document.querySelector('#wrap');
  const q = s => root.querySelector(s);
  const fields = Object.fromEntries([...root.querySelectorAll('[name]')].map(e=>[e.name,e]));
  const piano = q('.piano'), inputs = q('#wi');
  const show = text => q('output').textContent = text;
  let p, wrap, key, access, port;

  for (const select of [fields.lower, fields.upper])
    parts.forEach((name,i)=>select.add(new Option(name,i)));

  const scales = [q('#wlower'),q('#wupper')];
  scales.forEach((select,index)=>{
    select.add(new Option('Chromatic',-1));
    PianoWrap.scales.forEach((name,i)=>select.add(new Option(name,i)));
    select.onchange = ()=>{
      p.scales[index] = +select.value;
      paint();
      show(select.selectedOptions[0].text);
    };
  });

  function save() {
    try {
      localStorage.setItem(key,JSON.stringify({...p,presets:[...wrap.presets]}));
    } catch { show('Local storage unavailable'); }
  }

  function paint() {
    q('#wl').setAttribute('aria-pressed',wrap.latched);
    q('#wl').textContent = wrap.active ? 'Commands · '+wrap.part : 'Commands';
    q('#ws').setAttribute('aria-pressed',wrap.sustained);
    q('#wp').textContent = p.transpose.map(t=>t>0?'+'+t:t).join(' / ')+' st';
    scales.forEach((select,i)=>select.value=p.scales[i]);
    q('#wguide').textContent = (p.count===88
      ? 'In Commands, hold Scale and tap one of the next 12 keys.'
      : 'In Commands, hold the eighth key from the right. Choose a scale on the first five or last seven keys.')
      + (p.lights?' Gold marks altered notes or the selected scale.':'');
    for (const [name,e] of Object.entries(fields))
      e[e.type==='checkbox'?'checked':'value'] = p[name];
    ['sustain','modifier','middle','recordPedal'].forEach((name,i)=>{
      fields[name].disabled = p.pedals <= Math.min(i,2);
    });
    for (const b of piano.children) {
      const n = +b.value, role = wrap.active && wrap.role(n);
      const note = 'C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ')[n%12]+(Math.floor(n/12)-1);
      const value = wrap.choosing && role && role.startsWith('Value ') ? +role.slice(6) : -1;
      const selected = value>=0 && value===p.scales[+(wrap.part==='upper')];
      const shift = wrap.accidental(n);
      const degree = shift ? note[0]+(shift>0?'♯':'♭')+note.slice(1) : note;
      b.textContent = value>=0 ? (selected?'✓ ':'')+PianoWrap.scales[value] : role || degree;
      b.title = n+' · '+note+(role?' · '+role:'');
      b.classList.toggle('split',n===p.split);
      const lamp = selected || (!role && shift) ? '#ffda38'
        : role ? '#ff936b' : colors[n<p.split?p.lower:p.upper];
      b.style.setProperty('--lamp',p.lights ? lamp : 'transparent');
    }
    save();
  }

  function emit(type,a,b,c) {
    if(type==='change') paint();
    if(type==='message') show(a);
    if(type==='note') midi(3,16+a,b,c);
    if(type==='transport') pulse(a);
    if(type==='sustain') {
      midi(3,24,64,a);
      q('#ws').setAttribute('aria-pressed',!!a);
    }
  }

  function play(status,n,v,source) {
    wrap.input(status,n,v,source);
    const held = new Set([...wrap.held.keys()].map(id=>id%128));
    for(const b of piano.children) b.classList.toggle('hit',held.has(+b.value));
  }
  window.wrapInput = (s,n,v)=>{ if(p.enabled) play(s,n,v,0); };
  window.wrapReset = ()=>{
    wrap.reset();
    for(const b of piano.children) b.classList.remove('hit');
  };
  window.addEventListener('blur',window.wrapReset);
  q('#wr').onclick = window.wrapReset;
  q('#wl').onclick = ()=>wrap.modifier(!wrap.latched);
  q('#ws').onclick = ()=>{
    wrap.sustained = !wrap.sustained;
    emit('sustain',wrap.sustained?127:0);
  };

  function layout() {
    p.first = Math.min(p.first,128-p.count);
    fields.first.max = 128-p.count;
    fields.split.min = p.first+1;
    fields.split.max = p.first+p.count-1;
    if(p.split<=p.first || p.split>=p.first+p.count)
      p.split = p.first+Math.floor(p.count/2);
    piano.replaceChildren();
    for(let n=p.first;n<p.first+p.count;n++) {
      const b = document.createElement('button');
      b.value = n;
      if([1,3,6,8,10].includes(n%12)) b.className='sharp';
      b.onpointerdown = e=>{
        b.setPointerCapture(e.pointerId);
        play(144,n,102,e.pointerId+2);
      };
      b.onlostpointercapture = e=>play(128,n,0,e.pointerId+2);
      b.onclick = e=>{
        if(!e.detail){ play(144,n,102,1); play(128,n,0,1); }
      };
      piano.append(b);
    }
    paint();
    requestAnimationFrame(()=>piano.parentElement.scrollLeft=(p.split-p.first)*20-piano.parentElement.clientWidth/2);
  }

  function route() {
    if(native) Pocket.wrap(!!p.enabled);
    if(port) port.onmidimessage = p.enabled ? e=>window.wrapInput(...e.data) : null;
  }
  window.wrapDevice = (id,name)=>{
    if(wrap) window.wrapReset();
    key = 'p85.v1.'+(id ? (native?'usb.':'web.')+id : 'touch');
    p = {first:21,count:88,split:60,lower:1,upper:2,transpose:[0,0],
      pedals:2,sustain:64,modifier:67,middle:66,enabled:false,lights:false,recordPedal:false};
    try { Object.assign(p,JSON.parse(localStorage.getItem(key))); } catch {}
    fields.enabled.disabled = !id;
    q('#wd').textContent = id ? name+' · '+id : 'Touch keyboard · settings saved locally';
    wrap = new PianoWrap(p,emit);
    wrap.presets = new Map(p.presets);
    show('Enable sound and play either side of the split.');
    layout();
    route();
  };
  root.onchange = ({target:e})=>{
    if(!e.name) return;
    if(e.type==='checkbox') p[e.name]=e.checked;
    else if(e.value && e.validity.valid) p[e.name]=+e.value;
    if(['first','count','pedals','modifier','middle','sustain','enabled'].includes(e.name))
      window.wrapReset();
    if(['first','count'].includes(e.name)) layout();
    else paint();
    if(e.name==='enabled') route();
  };

  inputs.onchange = ()=>{
    if(port) port.onmidimessage = null;
    port = access.inputs.get(inputs.value);
    window.wrapDevice(port?.id,port?.name);
  };
  function scan() {
    inputs.replaceChildren(new Option('Touch only',''));
    for(const device of access.inputs.values())
      if(device.state==='connected') inputs.add(new Option(device.name,device.id));
    if(port && port.state==='connected') inputs.value=port.id;
    else if(port) inputs.onchange();
    if(inputs.length===1) show('No MIDI inputs connected');
  }
  q('#wm').onclick = async()=>{
    try {
      access = await navigator.requestMIDIAccess();
      access.onstatechange = scan;
      scan();
      q('#wm').hidden=true;
    } catch { show('Web MIDI unavailable or permission denied. Touch still works.'); }
  };
  inputs.hidden = q('#wm').hidden = native;
  inputs.add(new Option('Touch only',''));
  window.wrapDevice();
})();
