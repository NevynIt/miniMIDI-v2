if (new URLSearchParams(location.search).has('four')) {
  document.title='Four ports · Probe Hub · miniMIDI Labs';
  document.querySelector('body > main').remove();
  document.body.style.background='#f2f6f5';
  const shadow=document.querySelector('#r74').attachShadow({mode:'open'});
  shadow.append(document.querySelector('#four-template').content.cloneNode(true));
  const el=id=>shadow.getElementById(id);
  // On Pages both simulations share index.html, so preserve the current path.
  if (!location.pathname.endsWith('/simulator.html')) {
    const home=shadow.querySelector('a[href="./"]');
    home.href='./inspector.html';
    home.textContent='Inspector';
  }
  const names=['WeAct RP2350B','YD B · RP2040','YD C · RP2040','Zero · UART only'];
  const colors=['#087367','#315fb6','#914f15','#803d85'];
  const ink=['#65e6bf','#8dc5ff','#ffbf71','#eda8ee'];
  const paper=['#eaf9f4','#eef5ff','#fff5e9','#fff1ff'];
  const lines=el('matrix').querySelectorAll('tr');
  const wiring=[...lines].map(row=>[...row.cells].slice(1,5).map(c=>Number(c.textContent.slice(2))));
  let focus=2, rear=false;
  el('restart').onclick=()=>location.reload();
  el('print').onclick=()=>window.print();
  function drawMap(id,map=el("map"),back=rear) {
    // Mirror coordinates, keeping the silkscreen text readable from either side.
    const flip=x=>back?340-x:x;

    map.setAttribute('aria-label',(back?'Rear':'Front')+' of RP2040-Zero with USB up.'+(id===null?'':' P'+focus+' highlighted.'));
    const text=(x,y,label,color,size=12)=>`<text x="${flip(x)}" y="${y}" text-anchor="middle" fill="${color}" font-family="monospace" font-size="${size}">${label}</text>`;
    let svg=`<rect x="74" y="34" width="192" height="263" rx="8" fill="#205273" stroke="#81a3ab"/>
      <rect x="135" y="16" width="70" height="48" rx="5" stroke="#d4e5e6" fill="${back?'#345573':'#bbcbcf'}"/>`;
    svg+=text(170,44,'USB-C',back?'white':'#132d34');
    if (!back) {
      svg+='<path d="M127 96h81v67h-81zM130 196V88h76v110" fill="none" stroke="#6491a1"/>';
      svg+='<rect x="134" y="100" width="72" height="61" fill="#112831" rx="4"/>';
      svg+=text(170,126,'RP2040','#cde7e8')+text(170,144,'ZERO','#a1b5b7',11);
      for(const x of [140,200]) svg+=`<rect x="${x-13}" y="185" width="26" height="34" rx="4" fill="#102c34" stroke="#cddfe3"/><circle cx="${x}" cy="202" r="8" fill="#dad0b9"/>`;
      svg+=text(140,235,'BOOT','#cee4ea',10)+text(200,235,'RST','#cee4ea',10);
    } else {
      svg+=text(170,120,'REAR','#c9e6ef',15)+text(170,141,'MIRRORED','#c9e6ef',12);
      for(let j=0;j<2;j++) for(let i=0;i<6;i++) svg+=`<circle cx="${136+i*13}" cy="${174+j*13}" r="3" fill="#7a99a0"/>`;
      svg+=text(170,214,'Leave open','#c0dbe1',11);
    }
    const pad=(x,y,g,side)=>{
      const p=wiring.findIndex(r=>r.includes(g));
      const selected=id!==null && p===focus-1, col=p<0?(g==='GND'?'#ffde87':'#afc5cc'):ink[p];
      const tx=side?x-side*21:x, ty=side?y+4:y-14;
      svg+=`<circle cx="${flip(x)}" cy="${y}" r="${selected?8:6.5}" stroke="${selected?'white':col}" stroke-width="${selected?2:1.6}" fill="${selected?col:'#112831'}"/>`;
      if(selected)svg+=`<circle cx="${flip(x)}" cy="${y}" r="3" fill="#112831"/>`;
      svg+=text(tx,ty,g,col,typeof g==='string'?10:12);
    };
    [0,1,2,3,4,5,6,7,8].forEach((g,i)=>pad(252,52+24*i,g,1));
    ['5V','GND','3V3',29,28,27,26,15,14].forEach((g,i)=>pad(88,52+24*i,g,-1));
    [13,12,11,10,9].forEach((g,i)=>pad(122+24*i,284,g,0));
    [[277,42,277,134,306,95],[277,139,277,231,306,189],[132,306,224,306,178,324],[63,114,63,206,34,165]].forEach(([x,y,u,v,a,b],i)=>{
      svg+=`<path d="M${flip(x)} ${y}L${flip(u)} ${v}" stroke="${ink[i]}" stroke-width="${id!==null && i+1===focus?5:2}" stroke-linecap="round"/>`;
      svg+=text(a,b,'P'+(i+1),ink[i],14);
    });
    map.innerHTML=svg;
    if(id===null)return;
    el('face').setAttribute('aria-pressed',String(!rear));
    el('back').setAttribute('aria-pressed',String(rear));
    el('caption').textContent=(rear?'Rear · mirrored':'Front · component side')+' · USB up';
    const tails=['GP33 RX','GP32 TX','SWCLK','SWDIO'];
    if(id!==0){tails[0]='GP1 RX'; tails[1]='GP0 TX';}
    if(id===3) tails[2]=tails[3]='Open';
    const engine=['UART0','UART1','PIO1','PIO1'][focus-1];
    let card='<h3>P'+focus+' &nbsp; / &nbsp; '+names[id]+'<small>'+engine+'</small></h3><div class="pairs">';
    wiring[focus-1].forEach((pin,i)=>{
      card+='<span>'+['TX','RX','CLK','IO'][i]+'<b>GP'+pin+'</b>'+tails[i]+'</span>';
    });
    const directions=rear
      ? ['','Upper left edge ↓','Lower left edge ↓','Short edge →','Right edge ↑']
      : ['','Upper right edge ↓','Lower right edge ↓','Short edge ←','Left edge ↑'];
    el('pins').innerHTML=card+'</div><p>'+directions[focus]+'</p>';
  }
  drawMap(null,el('printFront'),false);
  drawMap(null,el('printBack'),true);
  FourHub().then(module=>{
    const act=module.cwrap('act','string',['number','number','number']);
    const uid=module.cwrap('uid','string',['number']);
    const get=module._readout, state=k=>get(0,k), rows=[];
    for (let n=1;n<=4;n++) {
      const row=document.createElement('div');
      row.className='port';
      row.style.setProperty('--c',colors[n-1]);
      row.style.setProperty('--wash',paper[n-1]);
      row.innerHTML=`<button class="name" aria-label="Inspect P${n}"><span>P${n}</span><span><strong></strong><small></small></span></button><div class="count"><span></span><small></small></div><button class="select"></button>`;
      el('ports').append(row);
      const q=selector=>row.querySelector(selector);
      q('.name').onclick=()=>{focus=n;paint();sound.play();};
      q('.select').onclick=()=>{focus=n;run(state(0)===n?10:6);};
      rows.push(q);
    }
    function paint() {
      const selected=state(0), online=!!get(focus,2);
      for(let n=1;n<=4;n++){
        const q=rows[n-1], id=get(n,0), uartOnly=id===3, enabled=!!get(n,2);
        q('.name').parentElement.classList.toggle('view',n===focus);
        q('.name').parentElement.classList.toggle('live',selected===n);
        q('.name').setAttribute('aria-pressed',String(n===focus));
        q('strong').textContent=names[id];
        q('.name small').textContent=uid(n);
        q('.count span').textContent=enabled?'TX '+get(n,3)+' · RX '+get(n,4):'UART off';
        q('.count small').textContent='Lost '+get(n,5)+' · Writes '+get(n,7);
        q('.select').textContent=uartOnly?'UART only':selected===n?'Deselect':'Select';
        q('.select').disabled=uartOnly||!enabled;
        q('.select').setAttribute('aria-label',q('.select').textContent+' P'+n);
      }
      el('active').textContent=selected?'P'+selected+' · SWD active':'SWD released';
      el('clock').textContent='115200 8N1 · '+(state(6)/1000).toFixed(2)+' s';
      el('queue').textContent=state(2)+' queued · '+state(4)+' stale · '+state(5)+' refused';
      el('pauseLabel').textContent='Pause P'+focus;
      el('swapLabel').textContent='Swap P'+focus+' with';
      if(el('peer').dataset.for!==String(focus)){
        el('peer').dataset.for=String(focus);
        el('peer').replaceChildren();
        for(let i=1;i<=4;i++) if(i!==focus)el('peer').add(new Option('P'+i,i));
        el('peer').value=focus%4+1;
      }
      el('loss').textContent=online?'Drop owner':'Reconnect';
      for(const id of ['run','run60','short','long','peer','swap'])el(id).disabled=!online;
      for(const id of ['enqueue','release','force'])el(id).disabled=!selected;
      el('apply').disabled=!state(2);
      el('stale').disabled=!state(7);
      drawMap(get(focus,0));
    }
    const {note}=ProbeSound;
    const losses=()=>rows.map((_,i)=>get(i+1,5));
    function score(before=losses(),refused=false) {
      const part=[];
      for(let n=1;n<=4;n++){
        const key=[50,54,57,62][n-1], t=.16*(n-1);
        if(!get(n,2)) continue;
        const lost=get(n,5)>before[n-1];
        // Port sets the bass, the attached fixture sets its upper voice.
        const level=focus===n?1:.58;
        part.push(note(key-(lost?12:0),t,lost ? .095 : .38,level));
        if(!lost)part.push(note([62,66,69,74][get(n,0)],t+.045,.22,level*.7));
        if(get(n,4)&&!lost)part.push(note(key+12,t+.1,.12,.32));
        if(state(0)===n)part.push(note(key+12,.68,.38));
      }
      for(let i=0;i<state(2);i++)part.push(note(74,.86+.09*i,.12,.55));
      if(refused)part.push(note(57,.79,.18),note(54,.95,.23));
      return part;
    }
    const sound=ProbeSound.mount(shadow,score);
    function run(action,arg=0,n=focus,listen=true) {
      const before=losses(), result=act(action,n,arg);
      el('event').textContent=result;
      el('event').classList.toggle('warn',/refused|Busy|ERROR|lost|invalid/.test(result));
      paint();
      if(listen)sound.play(()=>score(before,/refused|Busy|ERROR|first/.test(result)));
    }
    el('face').onclick=()=>{rear=false;paint();};
    el('back').onclick=()=>{rear=true;paint();};
    el('run').onclick=()=>run(1,1000);
    el('run60').onclick=()=>run(1,60000);
    el('short').onclick=()=>run(11,100);
    el('long').onclick=()=>run(11,250);
    el('swap').onclick=()=>run(7,+el('peer').value);
    el('stale').onclick=()=>run(5);
    el('enqueue').onclick=()=>run(8,0,state(0));
    el('apply').onclick=()=>run(9,0,state(0));
    el('release').onclick=()=>run(10,0,state(0));
    el('force').onclick=()=>run(3);
    el('loss').onclick=()=>run(get(1,2)?4:0);
    run(0,0,focus,false);
    el('loading').hidden=true;
    el('rig').hidden=false;
  }).catch(()=>el('loading').textContent='The local simulation could not load. The pin table is available below.');
}
