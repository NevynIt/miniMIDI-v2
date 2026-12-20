const el = id => document.getElementById(id);
const controls = ['tail','ram','speed','swap'].map(el);
const storageKey = 'miniMIDI.stackBoot.reverb.v1';
let models, choice, saved, key;

const labels = {
  'job us': ['Processing','µs',1], 'SRAM B': ['Internal SRAM','KiB',1024],
  'PSRAM B': ['PSRAM','KiB',1024], 'bus MB/s': ['Bus','MB/s',1],
  DMA: ['DMA channels','',1], 'return channels': ['Stereo return channels','',1]
};
const margin = ([used,max]) => max-used;
const route = b => b === 'A' ? 'A · Local insert' :
  'A · D0 1–2 → ' + b + ' · Reverb · D' + (b==='C'?2:1) + ' 13–14 → A';
function description(k,b) {
  const [long,ram,speed,swap] = k.split('-');
  return 'Board '+b+' · '+(+long?'Long at '+speed+' MB/s':'Short')+
    (+ram?' · 8 MiB':' · No PSRAM')+(+swap?' · Crossfade':'');
}
function render() {
  const [tail,ram,speed,swap] = controls;
  speed.disabled = tail.value==='0';
  key = [tail.value,ram.value,parseInt(speed.value),swap.value].join('-');
  const boards = models.cases[key];
  const fits = Object.keys(boards).filter(b=>!boards[b].blocked.length)
    .sort((a,b)=>margin(boards[b].limits['job us'])-margin(boards[a].limits['job us']));
  const best = fits[0];
  if (!fits.includes(choice)) choice = best;
  el('summary').textContent = best ? 'Board '+best+' leaves the most processing time. '+(fits.length>1?'Board '+fits[1]+' also fits.':'Only this board fits.') :
    'No board fits these settings. Your saved patch stays unchanged.';
  el('boards').innerHTML = Object.entries(boards).map(([b,{limits,blocked}])=>{
    const [,mode,voices] = models.boards[b];
    const cpu = margin(limits['job us']), ram = margin(limits['SRAM B'])/1024;
    const state = blocked.length?'Blocked':b===best?'Recommended':'Fits';
    return `<article class="${blocked.length?'blocked':''} ${choice===b?'selected':''}">
      <div class="line"><h2>Board ${b}</h2><b>${state}</b></div>
      <p>${voices} voices · ${mode===4?'Compiled FM':'FM chain'}</p>
      <strong>${Math.abs(cpu).toFixed(2)} µs</strong> ${cpu<0?'over budget':'free'}
      <progress aria-label="Processing usage" max="1" value="${Math.min(1,limits['job us'][0]/limits['job us'][1])}"></progress>
      <p>${Math.abs(ram)} KiB SRAM ${ram<0?'short':'free'}${blocked.includes('PSRAM B')?' · Needs PSRAM':''}</p>
      <button data-board="${b}" aria-pressed="${choice===b}" ${blocked.length?'disabled':''}>${blocked.length?'Cannot place':choice===b?'✓ Selected':'Choose '+b}</button></article>`;
  }).join('');
  el('path').textContent = choice ? route(choice) : 'No route available';
  el('help').textContent = choice ? 'Dry stays on A. The wet signal returns about 4 ms later.' :
    swap.value==='1'?'Try one effect at a time to release the old reverb’s memory and processing time.':
    ram.value==='0'?'Long history needs PSRAM. Choose Short or model 8 MiB per board.':
    'Try Short or compare a faster external memory transfer.';
  el('save').disabled = !choice;
  el('table').innerHTML = '<table><thead><tr><th>Used / limit</th><th>A</th><th>B</th><th>C</th></tr></thead><tbody>'+
    Object.entries(labels).map(([k,[name,unit,scale]])=>'<tr><th>'+name+' '+unit+'</th>'+
      Object.values(boards).map(({limits,blocked})=>'<td class="'+(blocked.includes(k)?'bad':'')+'">'+
        limits[k].map(v=>+(v/scale).toFixed(3)).join(' / ')+(blocked.includes(k)?' over':'')+'</td>').join('')+'</tr>').join('')+
    '<tr><th>Late blocks / 3,300</th>'+Object.values(boards).map(v=>'<td>'+v.late+'</td>').join('')+'</tr></tbody></table>';
  el('saved').textContent = saved ? 'Saved locally · '+description(...saved) : '';
}
el('boards').onclick = e => {
  const b = e.target.dataset.board;
  if (!b) return;
  choice = b;
  render();
  document.querySelector('[data-board="'+b+'"]').focus();
};
el('save').onclick = () => {
  if (!choice) return;
  try {
    localStorage.setItem(storageKey, JSON.stringify([key,choice]));
    saved = [key,choice];
    render();
  } catch { el('saved').textContent='Browser storage unavailable. Nothing saved.'; }
};
fetch('models.json').then(r=>r.json()).then(data=>{
  models=data;
  try {
    const [k,b] = JSON.parse(localStorage.getItem(storageKey) || '[]');
    if (models.cases[k]?.[b]?.blocked?.length===0) {
      saved=[k,b]; choice=b;
      k.split('-').forEach((v,i)=>controls[i].value=v+(i===2?' MB/s':''));
    }
  } catch {}
  el('storage').textContent='R13 recorded eight-stream reads on RP2040. A reserves 80 KiB for the buffers and worker. Minimum buffer fill in replay was '+data.storage.sf2[1]+' bytes for SF2 and '+data.storage.wav[1]+' bytes for WAV.';
  controls.forEach(c=>c.onchange=render);
  render();
}).catch(()=>el('summary').textContent='Could not load the placement model. Reload to retry.');
