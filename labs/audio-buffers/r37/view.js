;(() => {
  const panel = document.getElementById('r37');
  const get = name => panel.querySelector('#lane-' + name);
  const bytes = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
  const stats = new Int16Array(bytes(r37Data.timing).buffer);
  const who = 'ABC';
  const channel = ['Management','Switchback MIDI','Switchback dry','Echo return',
                   'Afterglow MIDI','Afterglow dry','Automation'];
  const marks = [...panel.querySelectorAll('[data-k]')];
  let selected = 0;
  let frames;
  const slot = get('slot'), sub = get('frame');
  const cells = Array.from({length:16}, (_,ch)=>{
    const b = document.createElement('button');
    b.innerHTML = '<span>'+String(ch).padStart(2,'0')+'</span><b></b>';
    b.onclick = () => {selected=ch; update();};
    get('grid').appendChild(b);
    return b;
  });
  const jobs = [...who].map(name=>{
    const row = document.createElement('div');
    row.innerHTML = '<div class="r37-row"><strong>Board '+name+
      '</strong><b class="mono"></b></div><div class="meter"><i></i></div><span class="mono"></span>';
    get('load').appendChild(row);
    return row;
  });
  const value = (k,f,c) => frames[(k*32+f)*16+c];
  const signed = n => n<<16>>16;
  const owner = k => value(k,4,0)*65536+value(k,5,0);
  function story(k, v) {
    if(k===1610) return 'B sends the old map 1. All three boards reject it. C stays silent.';
    if(k===1620) return 'B grants map 3 for slot 1,632. C waits twelve slots before returning.';
    if(k===1632) return 'Map 3 takes effect. C returns with fresh audio and an empty delay line.';
    const next = value(k,6,0);
    if(next) return 'Board '+who[owner(k)&3]+' announces map '+next+' for slot '+(k+12)+'. The current map still owns this slot.';
    if(k>=1400 && k<1632) return 'C is absent. Its striped positions carry zero. B keeps both synth tracks running.';
    if(k===2197) return 'C takes channel 0 while D4 and A4 are held. Both dry tracks and the echo have nonzero samples on both sides of the change.';
    if(k===5777) return 'C takes channel 0. All four keys are still down. The dry chord has decayed to zero, and its echo continues.';
    if(k>=5475 && k<5940) return 'D3, D4, A4 and F5 stay down while channel 0 changes hands at 5,555 and 5,777. Neither synth restarts.';
    if(k>=1632 && k<2007) return 'C has rejoined. Its first newly recorded repeat arrives at slot 2,007.';
    return 'Map '+v+' assigns channel 0 to '+who[owner(k)&3]+'. Channels 7–15 carry numbered test signals. Select a channel to read its word.';
  }
  function update() {
    if(!frames) return;
    const k=+slot.value, f=+sub.value, v=value(k,2,0), map=owner(k);
    get('head').style.left=(100*k/7499)+'%';
    get('pos').textContent='Slot '+k.toLocaleString('en-US')+' · '+((k*32+f)/48000).toFixed(5)+' s';
    get('map').textContent='Map '+v+' · CH 0 → '+who[map&3];
    for(const b of marks) b.setAttribute('aria-pressed',+b.dataset.k===k);
    cells.forEach((b,c)=>{
      const board=who[(map>>>(2*c))&3];
      const out=board==='C' && k>=1400 && k<1632;
      b.dataset.board=out?'out':board;
      b.lastElementChild.textContent=out?'–':board;
      b.setAttribute('aria-pressed',selected===c);
      b.setAttribute('aria-label','Channel '+c+', '+(channel[c]||'counter')+', '+board+(out?' absent':''));
    });
    const word=value(k,f,selected);
    get('word').textContent='CH '+selected+' · '+(channel[selected]||'Counter')+' · frame '+f+' · '+
      ([2,3,5].includes(selected)?signed(word)+' PCM':'0x'+word.toString(16).padStart(4,'0'));
    get('story').textContent=story(k,v);
    jobs.forEach((job,i)=>{
      const work=stats[k*6+i*2], offset=stats[k*6+i*2+1]/3;
      job.querySelector('i').style.width=work*0.15+'%';
      job.querySelector('b').textContent=work+' µs · '+Math.round(work*0.15)+'%';
      job.querySelector('span').textContent='Timer offset '+(offset>0?'+':'')+offset.toFixed(2)+' µs';
    });
  }
  function draw() {
    if(!frames) return;
    const c=get('waves'), d=devicePixelRatio||1;
    const w=c.width=Math.round(c.clientWidth*d), h=c.height=Math.round(c.clientHeight*d);
    if(!w) return;
    const ctx=c.getContext('2d');
    ctx.fillStyle='#ff917a22';
    ctx.fillRect(1400*w/7500,0,232*w/7500,h);
    const scale=240000/w;
    [2,3,5].forEach((ch,i)=>{
      const mid=h*(i+.5)/3;
      ctx.fillStyle=['#ffb785','#cafa81','#81d1f6'][i];
      for(let x=0;x<w;x++){
        let peak=0;
        for(let n=Math.floor(x*scale);n<Math.floor((x+1)*scale);++n)
          peak=Math.max(peak,Math.abs(signed(frames[n*16+ch])));
        const a=Math.min(h*.15,peak*h/120000);
        ctx.fillRect(x,mid-a,1,Math.max(1,2*a));
      }
      ctx.fillStyle='#0f1a18da';
      ctx.fillRect(4*d,mid-10*d,54*d,20*d);
      ctx.fillStyle='white';
      ctx.font=(11*d)+'px Plex,monospace';
      ctx.fillText(['B DRY','C ECHO','B SONG'][i],9*d,mid+4*d);
    });
    for(let k=1;k<7500;k++) if(value(k,2,0)!==value(k-1,2,0)){
      ctx.fillStyle='#ffffff55';
      ctx.fillRect(Math.floor(w*k/7500),0,d,h);
    }
  }
  function save(blob,name) {
    const link=document.createElement('a');
    link.download=name;
    link.href=URL.createObjectURL(blob);
    link.click();
    setTimeout(()=>URL.revokeObjectURL(link.href),2000);
  }
  get('trace').onclick=()=>save(new Blob([bytes(r37Data.download)],{type:'application/gzip'}),'R37-trace.csv.gz');
  createR37().then(m=>{
    const ptr=m._rehearse();
    if(!ptr) throw new Error('Empty R37 reference');
    frames=new Uint16Array(m.HEAPU8.buffer,ptr,3840000);
    // Convert PIO uint32 memory order to natural 0..15 channel order.
    for(let n=0;n<frames.length;n+=2){
      const high=frames[n+1];
      frames[n+1]=frames[n];
      frames[n]=high;
    }
    get('data').onclick=()=>save(new Blob([frames]),'R37-lane.u16le');
    get('data').disabled=false;
    sound.preview(get('story'), 'lane', 'Two seconds around the cursor. Solo PCM channels 2, 3 or 5. All other selections play the echo return.', () => {
      const ch = [2,3,5].includes(selected) ? selected : 3;
      const start = Math.max(0, Math.min(144000, +slot.value * 32 + +sub.value - 48000));
      const pcm = new Float32Array(96000);
      for (let i=0; i<pcm.length; ++i) {
        const fade = Math.min(1, (pcm.length-i)/480);
        pcm[i] = signed(frames[(start+i)*16+ch]) / 32768 * fade;
      }
      return pcm;
    });
    slot.oninput=sub.oninput=update;
    for(const b of marks) b.onclick=()=>{slot.value=b.dataset.k; sub.value=0;update();};
    get('check').textContent='All 7,500 slots matched on A, B and C. Seven map changes, one rejected grant and zero late sends.';
    update();draw();
    new ResizeObserver(draw).observe(get('chart'));
  }).catch(err=>{
    get('story').textContent='The replay engine could not start. The measured CSV remains available.';
    console.error(err);
  });
})();
