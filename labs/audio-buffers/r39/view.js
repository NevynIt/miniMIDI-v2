function turnReplay(trials, archive) {
  const panel = document.querySelector('#r39');
  const get = id => panel.querySelector('#turn-' + id);
  const alphabet = ['A','B','C'];
  const names = ['Wide turns','Rotate','No B vote','B absent','Rejoin','Repeat'];
  const cases = Object.keys(trials).filter(k => k.startsWith('G'));
  const stories = [
    'One sender takes the middle word per frame. A still sends every frame number.',
    'Each colour is one driver. Step through six different assignments and check the gap after the last word.',
    'B withheld its vote. All three saw A and C only. No commit was possible. A kept sending numbers and all payload slots stayed free.',
    'B voted and then stayed silent. Nobody took its slots. A and C detected the missing B pattern.',
    'B rejoined after a fresh proposal, all three votes and a new commit. The expired permission could not be replayed.',
    'A second fresh grant repeated the rotation. Each receiver checked the two other boards as well as its own word.'
  ];
  let choice=1, writer=0, end=0;
  const slider=get('index');
  const idle=get('idle');
  function mark(group,i) {
    Array.from(get(group).children).forEach((b,j)=>b.setAttribute('aria-pressed',j===i));
  }
  function showFrame() {
    const k=cases[choice], take=trials[k], i=Number(slider.value), start=i*8;
    const words=take.words.slice(start,start+8);
    const seeIdle=idle.getAttribute('aria-pressed')==='true';
    const voted=alphabet.filter((b,j)=> take.votes[0] & (1<<j)).join(' ');
    get('grant').textContent='Votes '+voted+' · '+(take.commit.every(Boolean)?'Committed':'No grant');
    get('frame').textContent='Session '+Number(k.slice(2))+' · Frame '+(5+i);
    slider.setAttribute('aria-valuetext',get('frame').textContent);
    const strip=get('strip'), table=get('words');
    strip.replaceChildren();
    table.replaceChildren();
    function row(cells){
      const line=document.createElement('div');
      for(const value of cells) {
        const cell=document.createElement('span');
        cell.textContent=value;
        line.appendChild(cell);
      }
      table.appendChild(line);
    }
    row(['Word','A read','B read','C read']);
    words.forEach((v,j)=>{
      const seg=document.createElement('span');
      seg.dataset.who=v?v[0]:'-';
      seg.textContent=v?v[0]:'–';
      const detail=document.createElement('small');
      detail.textContent=!j?'SYNC':v?'DATA':'GAP';
      seg.appendChild(detail);
      seg.setAttribute('aria-label','Bits '+j*32+' to '+(j*32+31)+' · '+(v?v[0]+' '+detail.textContent:'released'));
      strip.appendChild(seg);
      if(v||seeIdle)row([j+' · '+(v?v[0]:'–'),...alphabet.map(b=>take.rx[b][start+j])]);
    });
    get('story').textContent=stories[choice]+(seeIdle?' Gap readings can retain the previous level. A dash means no enabled writer, regardless of the value read.':'');
    mark('cases',choice);
  }
  names.forEach((name,i)=>{
    const button=document.createElement('button');
    button.textContent=name;
    button.onclick=()=>{
      choice=i;
      slider.max=trials[cases[i]].words.length/8-1;
      slider.value=0;
      showFrame();
    };
    get('cases').appendChild(button);
  });
  slider.oninput=showFrame;
  for (const [name,n] of [['prev',-1],['next',1]])get(name).onclick=()=>{
    const len=Number(slider.max)+1;
    slider.value=(Number(slider.value)+n+len)%len;
    showFrame();
  };
  idle.onclick=()=>{
    idle.setAttribute('aria-pressed',idle.getAttribute('aria-pressed')!=='true');
    showFrame();
  };
  showFrame();
  sound.preview(get('story'), 'turns', 'Start at the selected frame and cycle through three turns. Sync sounds low, each writer has its own pitch and free words stay silent.', () => {
    const words = trials[cases[choice]].words;
    const notes = [0,1,2].flatMap(i => {
      const start = (Number(slider.value) + i) * 8 % words.length;
      const fields = words.slice(start,start+8).flatMap((word,j) => word ? [[j*32,32,word[0],j===0]] : []);
      return frameNotes(fields, i, 1);
    });
    return sound.notes(notes);
  });
  function displayEvidence() {
    const b=alphabet[writer];
    const main=trials['I'+b+'D'+end],pad=trials['I'+b+'P'+end];
    get('traces').replaceChildren();
    for(const [label,t,c] of [['PIO direction',main,'#cafa81'],['Pad enable',pad,'#ffb785']]){
      const row=document.createElement('div');
      const ns='http://www.w3.org/2000/svg';
      const svg=document.createElementNS(ns,'svg');
      svg.setAttribute('viewBox','0 0 768 60');
      svg.setAttribute('preserveAspectRatio','none');
      svg.setAttribute('role','img');
      svg.setAttribute('aria-label',label+' for '+b+' across three frames');
      for (const x of [64,384,704]) {
        const slot=document.createElementNS(ns,'rect');
        for (const [attr,val] of Object.entries({x,y:0,width:32,height:60,fill:'#40504b'})) slot.setAttribute(attr,val);
        svg.appendChild(slot);
      }
      const path=document.createElementNS(ns,'path');
      path.setAttribute('d','M0 49 '+t.trace.map(([x,y])=>'H'+x+'V11H'+y+'V49').join(' ')+'H768');
      path.setAttribute('stroke',c);
      path.setAttribute('stroke-width',1.25);
      path.setAttribute('fill','none');
      svg.appendChild(path);
      row.append(label,svg);
      get('traces').appendChild(row);
    }
    const levels=main.levels.map(v=>v.split('').join(' '));
    get('pull').textContent='After '+b+' ended '+(end?'high':'low')+', '+main.peer+' applied the weak pulls. A, B and C read '+levels[1]+' with pull-up and '+levels[0]+' with pull-down. All pulls were then removed.';
    mark('writers',writer);
    mark('ends',end);
  }
  Array.from(get('writers').children).forEach((b,i)=>b.onclick=()=>{writer=i;displayEvidence();});
  Array.from(get('ends').children).forEach((b,i)=>b.onclick=()=>{end=i;displayEvidence();});
  displayEvidence();
  sound.preview(get('pull'), 'release', 'Each of the three pulse groups plays the selected writer and its pad a fifth apart. A high ending raises both by an octave.', () => {
    const b = alphabet[writer], notes = [];
    for (const [channel, interval] of [['D',0],['P',7]]) {
      const trace = trials['I'+b+channel+end].trace;
      for (let i=0; i<3; ++i) {
        const pulses = trace.filter(([at]) => Math.floor(at/256) === i);
        const first = pulses[0][0], last = pulses.at(-1)[1];
        notes.push([first/320, voice(b)+interval+12*end, (last-first)/320, .004*pulses.length]);
      }
    }
    return sound.notes(notes);
  });
  function save(blob,name) {
    const href=URL.createObjectURL(blob);
    const a=document.createElement('a');
    a.href=href;
    a.download='miniMIDI-R39-'+name;
    a.click();
    setTimeout(()=>URL.revokeObjectURL(href),1200);
  }
  get('raw').onclick=()=>save(new Blob([Uint8Array.from(atob(archive),c=>c.charCodeAt(0))]),'samples.tar.xz');
  get('json').onclick=()=>save(new Blob([JSON.stringify(trials,null,2)],{type:'application/json'}),'trials.json');
}
