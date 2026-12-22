(() => {
'use strict';
const $=id=>document.getElementById(id);
const sound=window.LabSound, fixture=/*STAGE*/{};
const rate=48000, bar=96000, span=2*bar;
const mint='#84efcb', gold='#ffbf73', lilac='#ccb3ff';
const pitch=k=>['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'][k%12]+(Math.floor(k/12)-1);
const names=['original','hesitation','chord','unpatched','played','grid','reply','trade','canon'];
const firstFrame=[0,0,2*bar,0,0,0,0,4*bar,0];
let engine, pair, captured, edit, selection=1;
let pass=7, result, hits=[], anchor=0, frame=0, started, source, buffer, animation, running=false, loop=false;
const originalRuns=new Map();
const white=[60,62,64,65,67,69,71,72];
let chosen=0xaa, lastPlayed=chosen;

// The sender WAVs contain the R127 model's first two bars including markers.
function canon() {
  const pcm=new Int16Array(2*span);
  const side=$('desk').value;
  const notes=[];
  for (const [i,role] of ['A','C'].entries()) {
    if (side!=='split' && side!==role) continue;
    const raw=new Uint8Array(4*span);
    for (const [at,chars] of fixture[role])
      raw.set(Uint8Array.from(atob(chars), c=>c.charCodeAt(0)),at);
    const stereo=new Int16Array(raw.buffer);
    if (side==='split')
      for (let f=0;f<span;f++) pcm[2*f+i]=(stereo[2*f]+stereo[2*f+1])/2;
    else pcm.set(stereo);
    for (const [r,a,b,key,v] of fixture.notes) {
      if (role===r) notes.push([a,2,i,144,key,v],[b,2,i,128,key,v]);
    }
  }
  return {pcm,notes:notes.sort((a,b)=>a[0]-b[0]),frames:span};
}
function voices() {
  if (pass===8) return [['Alpha',gold],['Charlie',mint]];
  if (pass===6) return [['Reed · captured reply',lilac]];
  if (pass===4) return [['Reed · played',mint]];
  if (pass===5) return [['Reed · grid',gold]];
  const lanes=[['Keys',mint],['Grid',gold]];
  if (pass===2) lanes.push(['Delta',lilac]);
  return lanes;
}
function melody() {
  const active=new Map(), out=[];
  for (const [at,track,s,st,k,v] of result.notes) {
    if (track!==2 && track!==5) continue;
    const id=s+'-'+k, channel=st>>4;
    if (channel===9 && v) {
      const lane=pass===8 ? s : result.frames===span ? 0 : s===20 ? 2 : s===6 || s===17 ? 1 : 0;
      const note={at,k,lane,off:result.frames};
      active.set(id,note);
      out.push(note);
    } else if ((channel===8 || channel===9) && active.has(id)) {
      active.get(id).off=at;
      active.delete(id);
    }
  }
  return out;
}
function plot() {
  const svg=$('score'), W=svg.clientWidth, H=svg.clientHeight;
  const lanes=voices(), X=f=>(f-anchor)*W/span, local=hits.filter(h=>h.at<anchor+span && h.off>anchor);
  const keys=local.map(n=>n.k), lo=Math.min(...keys,62), hi=Math.max(...keys,72);
  const y=k=>H-69-(k-lo)/(hi-lo)*(H-110);
  const labels=[];
  let s='';
  for (let i=0;i<8;i++) {
    const x=i*W/8;
    if (i%2===0) s+=`<rect x="${x}" width="${W/8}" height="${H-46}" fill="#151a1d"/>`;
    s+=`<path d="M${x} 0V${H-46}" stroke="${i%4===0?'#687680':'#354046'}" stroke-dasharray="${i%4===0?'none':'3 5'}"/>`;
    s+=`<text x="${x+5}" y="17" font-size="11" fill="#9baab1" font-family="Plex, monospace">${1+anchor/bar+Math.floor(i/4)}.${i%4+1}</text>`;
  }
  for (const h of local) {
    const color=lanes[h.lane][1], x=Math.max(0,X(h.at)), w=Math.max(3, X(h.off)-x);
    const unison=h.lane===1 && local.some(n=>n.lane===0 && n.k===h.k && h.at<n.off && n.at<h.off);
    const sy=y(h.k)+(unison ? 10 : 0);
    const text=pitch(h.k);
    s+=`<g opacity=".96"><title>${text} · ${h.at}–${h.off}</title><rect x="${x}" y="${sy-5}" rx="3" width="${w}" height="10" fill="${color}"/><path d="M${x+1} ${sy-7}v14" stroke="${color}" stroke-width="2"/></g>`;
    if (!unison && !labels.some(([a,b])=>Math.abs(a-x)<25&&Math.abs(b-sy)<17)) {
      labels.push([x,sy]);
      s+=`<text x="${Math.min(x+3,W-28)}" y="${sy-10}" font-family="Plex, monospace" font-size="11" fill="${color}">${text}</text>`;
    }
  }
  const mid=H-22;
  let wave='';
  for (let i=0;i<W;i+=2) {
    let l=0,r=0;
    for (let j=Math.floor(i*span/W);j<Math.min(span,Math.floor((i+2)*span/W));++j) {
      const a=(anchor+j)*2;
      l=Math.max(l,Math.abs(result.pcm[a])); r=Math.max(r,Math.abs(result.pcm[a+1]));
    }
    if (l+r) wave+=`M${i} ${mid-19*Math.sqrt(l/16000)}V${mid+19*Math.sqrt(r/16000)}`;
  }
  s+=`<path d="M0 ${mid}H${W}" stroke="#3b484c"/><path d="${wave}" stroke="#85989f" stroke-width="1.25"/>`;
  svg.innerHTML=s;
  svg.setAttribute('aria-label',local.map(h=>lanes[h.lane][0]+' '+pitch(h.k)+' at frame '+h.at).join(', '));
  $('bars').textContent=`Bars ${anchor/bar+1}–${anchor/bar+2}`;
  $('legend').innerHTML=lanes.filter((_,i)=>local.some(h=>i===h.lane))
    .map(([name,c])=>`<span style="--tone:${c}">${name}</span>`).join('');
  for (const b of $('cues').children) b.setAttribute('aria-current',String(+b.dataset.bar===anchor/bar));
}
function guide() {
  if (pass===7 && anchor===4*bar)
    return 'Grid leads on the right. The played take answers on the left a beat later. They swap roles in bar 6.';
  if (pass===2) return [
    'Record D4, F4, A4 and C5 on Reed E.',
    'The first reply misses its deadline. Your chord lifts before the downbeat. Listen for Bell in bar 5.',
    'Delta answers the released chord on Bell. Memory receives only these four notes and their releases.',
    'The damaged reply is skipped. Kit and Bass return, followed by a live chord over the loop.'
  ][anchor/span];
  if (pass===8) return 'Alpha plays straight. Charlie leans back on F4. Both strike D4 together, then release at different times.';
  if (pass===6) return 'The captured answer plays alone on Reed E. Delta is off. Pick a note below and change its pitch.';
  if (pass===4 || pass===5) return 'Compare F4 at 676 ms as played and 625 ms on the grid. Both solos use the same Reed voice.';
  return ['The first F4 lands '+(pass===0?'1':'51')+' ms behind the beat. Listen for it on the next pass.',
          'Hands off. The recorded clip comes back on the grid as the tone opens.',
          'Kit and Bass drop out for two bars. The grid keeps going.',
          'Kit and Bass return. The pedal sustains a live Dm7 over the recorded clip.'][anchor/span];
}
function paint(f) {
  const at=Math.min(result.frames-span,Math.floor(f/span)*span);
  if (at!==anchor) {
    anchor=at;
    plot();
    $('guide').textContent=guide();
  }
  $('head').style.left=((f-anchor)*100/span)+'%';
  $('position').value=f-anchor;
  $('position').setAttribute('aria-valuetext',f.toLocaleString('en-US')+' frames, '+(f/rate).toFixed(3)+' seconds');
  $('clock').textContent=(f/rate).toFixed(2);
  if (pass===6) [...$('notes').children].forEach((el,i)=>
    el.classList.toggle('active',running && f>=hits[i].at && f<hits[i].off));
}

function clock() {
  if (!running) return frame;
  const seconds=(source?sound.context().currentTime:performance.now()/1000)-started;
  const n=frame+Math.max(0,Math.floor(seconds*rate));
  return loop ? anchor+(n-anchor)%span : Math.min(n,result.frames);
}
function stop() {
  cancelAnimationFrame(animation);
  if (source) {
    source.stop();
    source.disconnect();
    source=null;
  }
}
function tick() {
  const f=clock();
  if (f===result.frames) return seek(f,false);
  paint(f);
  animation=requestAnimationFrame(tick);
}
function seek(f,go=running) {
  stop();
  frame=f;
  running=go && f<result.frames;
  paint(f);
  $('play').querySelector('span').textContent=running?'Pause':f===result.frames?'Replay':'Play';
  $('play').querySelector('path').setAttribute('d',running?'M3 2h4v14H3zM11 2h4v14h-4z':'M3 2L16 9L3 16Z');
  if (!running) return;
  if (sound.listening) {
    const ctx=sound.context();
    if (!buffer) {
      buffer=ctx.createBuffer(2,result.frames,rate);
      for (let i=0;i<2;i++) {
        const channel=buffer.getChannelData(i);
        for (let f=0;f<result.frames;f++) channel[f]=result.pcm[2*f+i]/32768;
      }
    }
    source=ctx.createBufferSource();
    source.buffer=buffer;
    source.connect(sound.output);
    source.loop=loop;
    source.loopStart=anchor/rate;
    source.loopEnd=(anchor+span)/rate;
    started=ctx.currentTime;
    source.start(started,f/rate);
  } else started=performance.now()/1000;
  animation=requestAnimationFrame(tick);
}

function show(mode) {
  const next=mode===8?canon():originalRuns.get(mode) ??
    Take125.run(engine,mode,mode===6?edit:pair);
  stop();
  pass=mode;
  result=next;
  hits=melody();
  buffer=null;
  anchor=-1;
  $('selectDesk').hidden=mode!==8;
  $('chordPanel').hidden=mode!==2;
  $('cues').hidden=result.frames===span;
  $('length').textContent='/ '+result.frames/rate+' s';
  document.querySelectorAll('[data-pass]').forEach(b=>b.setAttribute('aria-pressed',String(+b.dataset.pass===pass)));
  for (const b of $('notes').children) b.classList.remove('active');
  seek(firstFrame[mode]);
}

function light(mask) {
  chosen=mask;
  const keys=white.filter((k,i)=>mask&(1<<i));
  [...$('keyboard').children].forEach((b,i)=>{
    const held=!!(mask&(1<<i));
    b.setAttribute('aria-pressed',String(held));
    b.disabled=!held && keys.length===4;
  });
  $('ask').disabled=!chosen;
  $('keep').disabled=chosen!==lastPlayed;
  const answer=originalRuns.get(2).take.rows.filter(row=>row[4]===144).map(row=>pitch(row[5]));
  $('answerLine').textContent=chosen===lastPlayed ?
    keys.map(pitch).join('  ·  ')+'  →  '+answer.join('  ·  ')+'. Keep reply copies these four notes into the editor.' :
    'Play the chord to get a new answer. Your current edit stays in place until you keep a reply.';
}
function setupChord() {
  for (const [i,k] of white.entries()) {
    const b=document.createElement('button');
    b.textContent=pitch(k);
    b.onclick=()=>light(chosen^(1<<i));
    $('keyboard').append(b);
  }
  light(chosen);
  $('empty').onclick=()=>light(0);
  $('dm').onclick=()=>light(0xaa);
  $('ask').onclick=()=>{
    stop();
    running=false;
    // The real adapter polls held voices at 7 s. Start in bar four,
    // before the call. A two-bar preview loop would cut the answer off.
    if (loop) { loop=false; $('loop').setAttribute('aria-pressed','false'); }
    originalRuns.set(2,Take125.run(engine,2,null,-1,0,chosen));
    lastPlayed=chosen;
    light(chosen);
    show(2);
    seek(3*bar,true);
  };
  $('keep').onclick=()=>{
    captured=edit=originalRuns.get(2).take;
    selection=1;
    replyKeys();
    show(6);
    $('result').textContent='Kept the four-note reply. Delta is muted.';
  };
}
function replyKeys() {
  const controls=$('notes');
  const keys=edit.rows.filter(r=>r[4]>>4===9 && r[6]).map(r=>r[5]);
  keys.forEach((v,i)=>{
    const b=controls.children[i];
    b.textContent=pitch(v);
    b.setAttribute('aria-label','Note '+(i+1)+' · '+pitch(v));
    b.setAttribute('aria-pressed',String(i===selection));
  });
  const current=keys[selection];
  $('try').textContent=selection===1?'Try B♭5':'Note 2 → B♭5';
  $('lower').disabled=current<=0;
  $('raise').disabled=current>=127;
  $('undo').disabled=JSON.stringify(edit.rows)===JSON.stringify(captured.rows);
  $('editStatus').textContent=`Note ${selection+1} · ${pitch(current)}. Change the pitch and keep its timing.`;
}
function changePitch(value) {
  const changed=Take125.run(engine,6,edit,selection,value);
  edit=Take125.exportEdit(edit,changed);
  replyKeys();
  show(6);
}
function pressNote(i) {
  selection=i;
  replyKeys();
  show(6);
}
function save(name,bytes,type) {
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([bytes],{type}));
  a.download=name; a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),1000);
}
function wav() {
  const bytes=new ArrayBuffer(44+result.pcm.byteLength);
  const view=new DataView(bytes);
  const put=(offset,s)=>[...s].forEach((c,i)=>view.setUint8(offset+i,c.charCodeAt(0)));
  put(0,'RIFF'); put(8,'WAVEfmt '); put(36,'data');
  for (const [k,v] of [[4,bytes.byteLength-8],[16,16],[24,rate],[28,rate*4],[40,result.pcm.byteLength]])
    view.setUint32(k,v,true);
  for (const [k,v] of [[20,1],[22,2],[32,4],[34,16]]) view.setUint16(k,v,true);
  new Int16Array(bytes,44).set(result.pcm);
  save('After-you-'+names[pass]+(pass===8?'-'+$('desk').value:'')+'.wav',bytes,'audio/wav');
}
async function load(file) {
  if (!file) return;
  seek(clock(),false);
  try {
    if (file.size>32768) throw Error('Choose a small Memory take.');
    const data=JSON.parse(await file.text());
    if (data.rows?.length===8 && data.rows.every(r=>r[3]===2)) {
      Take125.run(engine,6,data);
      captured=edit=Take125.doc(data.rows.toSorted((a,b)=>a[1]-b[1] || a[0]-b[0]));
      replyKeys();
      show(6);
    } else {
      Take125.run(engine,4,data); Take125.run(engine,5,data); Take125.run(engine,7,data);
      pair=data;
      show(7);
    }
    $('result').textContent='Opened '+file.name+' · Your original file is unchanged.';
  } catch (e) {
    $('result').textContent='Couldn’t open this take. Choose a played + grid or reply JSON from After you.';
  }
  $('upload').value='';
}

async function boot() {
  engine=await createAnswer();
  for (const mode of [0,1,2]) originalRuns.set(mode,Take125.run(engine,mode));
  setupChord();
  pair=originalRuns.get(1).take;
  captured=edit=originalRuns.get(2).take;
  for (let i=0;i<4;i++) {
    const b=document.createElement('button');
    b.onclick=()=>pressNote(i);
    $('notes').append(b);
  }
  replyKeys();
  // Reference F4 gate lengths, including the 48-frame release offset.
  document.querySelectorAll('#timing button').forEach((b,i)=>{
    const line=i===0?originalRuns.get(0).take:pair;
    const j=i===2?10:2;
    const t=i===2?222000:30000;
    const rail=b.querySelector('i');
    rail.style.setProperty('--start',(line.rows[j][1]-t)/60.48+'%');
    rail.style.setProperty('--width',(line.rows[j+1][1]-line.rows[j][1])/60.48+'%');
  });
  $('echo').innerHTML=[0,1].map((row)=>{
    const coord=(i)=>[18+(pair.rows[row*8+i*2][1]-row*span)/540,73-3.6*(pair.rows[row*8+i*2][5]-62)-22*row];
    const points=[0,1,2,3].map(coord);
    const tone=row?gold:mint;
    return `<g fill="${tone}"><polyline points="${points.map(p=>p.join(',')).join(' ')}" fill="none" stroke="${tone}" stroke-width="1.5" opacity=".6"/>${points.map(([x,y])=>`<rect x="${x-10}" y="${y-5}" width="22" height="10" rx="3"/>`).join('')}</g>`;
  }).join('');
  $('instrument').hidden=false;
  $('loading').hidden=true;
  show(7);
  for (const b of document.querySelectorAll('[data-pass]')) b.onclick=()=>show(+b.dataset.pass);
  for (const b of $('cues').children) b.onclick=()=>seek(+b.dataset.bar*bar);
  $('desk').onchange=()=>show(8);
  $('lower').onclick=()=>changePitch(edit.rows[selection*2][5]-1);
  $('raise').onclick=()=>changePitch(edit.rows[selection*2][5]+1);
  $('try').onclick=()=>{ selection=1; changePitch(82); };
  $('undo').onclick=()=>{ edit=captured; replyKeys(); show(6); };
  $('play').onclick=()=>seek(frame===result.frames?firstFrame[pass]:clock(),!running);
  $('restart').onclick=()=>seek(anchor);
  $('loop').onclick=()=>{ const f=clock(); loop=!loop; $('loop').setAttribute('aria-pressed',String(loop)); seek(f); };
  $('position').oninput=e=>seek(anchor+Math.min(span-1,+e.target.value));
  $('position').onkeydown=e=>{
    if (e.shiftKey || !['ArrowLeft','ArrowRight'].includes(e.key)) return;
    e.preventDefault();
    const cell=Math.round((clock()-anchor)/6000)+(e.key==='ArrowRight'?1:-1);
    seek(anchor+Math.min(span-1,Math.max(0,cell*6000)));
  };
  $('wav').onclick=wav;
  $('pair').onclick=()=>save('played-grid.json',JSON.stringify(pair)+'\n','application/json');
  $('reply').onclick=()=>save('delta.json',JSON.stringify(edit)+'\n','application/json');
  for (const [id,name] of Object.entries({timings:'hesitation',duet:'trade',events:'chord',canon:'canon',matrix:'routes'}))
    $(id).onclick=()=>save(name+'.csv',fixture[name],'text/csv');
  $('open').onclick=()=>$('upload').click();
  $('upload').onchange=e=>load(e.target.files[0]);
  sound.onMonitor(()=>{ if (running) seek(clock()); });
  window.addEventListener('pagehide',()=>seek(clock(),false));
  new ResizeObserver(plot).observe($('score'));
}
boot().catch(err=>{ $('loading').hidden=false; $('loading').textContent='The local player could not start.'; console.error(err); });
})();
