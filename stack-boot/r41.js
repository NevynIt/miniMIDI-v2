const field = id => document.getElementById(id);
const notes = {
  retry: [5, 'Original', null, 'A stopped after three attempts', 'With all three receipt reads suppressed on page 4, A stopped sending. Its transaction counter cleared on restart. B let the incomplete transfer expire.'],
  restart: [6, 'Interrupted', 0, 'B rejected the next page', 'The old transfer could not continue after a B reset. A had to open a new session.'],
  deny: [16, 'Original', null, 'Verification alone did not authorize a boot', 'The activation digest was wrong. B stayed on version 1 after the staging timeout.'],
  stall: [16, 'Rollback', 1, 'The watchdog restored version 1', 'B recorded the trial before entering version 2. A deliberate stall prevented confirmation, so the next boot skipped the spent trial.'],
  accept: [16, 'Confirmed', 2, 'The same pages were safe to retry', 'A suppressed the first receipt on pages 2 and 15. B acknowledged both duplicates and confirmed the update.']
};
fetch('results/times.json').then(r=>r.json()).then(data=>{
  const picker = field('case');
  function show() {
    const k=picker.value;
    const [pages,boot,index,title,text]=notes[k];
    field('bytes').textContent=pages+' / 16 pages';
    field('send').textContent=data.transfer[k].toFixed(2)+' ms';
    field('boot').textContent=boot;
    field('time').textContent=index===null?'—':data.boot[index].toFixed(2)+' ms';
    field('origin').textContent=index===null?'Expiry checked after timeout':'First status reply';
    field('version').textContent=k==='accept'?'Version 2':'Version 1';
    field('pitch').textContent=k==='accept'?'65.4 Hz':'130.8 Hz';
    field('reason').textContent=title;
    field('detail').textContent=text+(k==='accept'?' Another reset confirmed version 2 in '+data.boot[3]+' ms.':'');
  }
  picker.onchange=show;
  picker.disabled=false;
  show();
}).catch(()=>field('reason').textContent='Recording unavailable');

fetch('full/results/times.json').then(r=>r.json()).then(data=>{
  const ms=v=>v.toFixed(2)+' ms';
  const slider=field('sector');
  function inspect(){
    const n=Number(slider.value);
    field('count').textContent=n+' / 356';
    field('sectorInfo').textContent='Sector '+(n-1)+' · '+ms(data.sectorMs[n-1])+' · '+(n*4096).toLocaleString('en-US')+' bytes sent';
    field('checkpoint').textContent=n===352?'B restarted here, with four sectors left.':n<352?'Before the restart.':'After A requested a verified resume.';
  }
  slider.oninput=inspect;
  inspect();
  field('duration').textContent=((data.sendMs[0]+data.sendMs[1])/1000).toFixed(2)+' s';
  field('fallback').textContent=ms(data.bootMs[1]);
  field('healthy').textContent=ms(data.bootMs[2]);
  field('recovery').textContent='After 352 sectors B restarted in '+ms(data.bootMs[0])+'. It rejected the next sector until the prefix was verified in '+ms(data.resumeMs)+'. A then sent the last four sectors. C answered '+data.witness+' witness checks.';
  field('hash').textContent='Candidate SHA-256 · '+data.sha256;
  field('verify').textContent='Full image verification requests took '+data.hashMs.map(ms).join(' and ')+'. The confirmed sampler returned in '+ms(data.bootMs[3])+' after reset.';
}).catch(()=>field('recovery').textContent='Recording unavailable');

Promise.all(['uart.json','full/results/times.json'].map(url=>fetch(url).then(r=>r.json()))).then(([uart,bus])=>{
  if(uart.sha256!==bus.sha256 || uart.bytes!==bus.bytes) throw Error('different images');
  const seconds=run=>(run.sendMs[0]+run.sendMs[1])/1000;
  const delta=seconds(bus)-seconds(uart);
  field('uartTime').textContent=seconds(uart).toFixed(2)+' s';
  field('busTime').textContent=seconds(bus).toFixed(2)+' s';
  field('savedTime').textContent=delta.toFixed(2)+' s';
  field('retries').textContent=uart.retries+' automatic UART retries · '+uart.witness+' witness replies';
  field('uartTotal').textContent='From the initial identity checks, UART reached full verification in '+(uart.firstVerifiedMs/1000).toFixed(2)+' s, including the late interruption. With the deliberate failed boot and rollback, B reached confirmed boot in '+(uart.firstConfirmedMs/1000).toFixed(2)+' s.';
  const stages=[
    ['Reset to original',r=>r.bootMs[0]],
    ['Verify prefix',r=>r.resumeMs],
    ['Verify full image',r=>r.hashMs[0]],
    ['Rollback',r=>r.bootMs[1]],
    ['Verify again',r=>r.hashMs[1]],
    ['Healthy boot',r=>r.bootMs[2]],
    ['Confirmed reset',r=>r.bootMs[3]]
  ];
  for(const [name,get] of stages){
    const row=field('comparisonRows').insertRow();
    const label=document.createElement('th');
    label.scope='row';
    label.textContent=name;
    row.append(label);
    for(const run of [uart,bus]) row.insertCell().textContent=(get(run)/1000).toFixed(3)+' s';
  }
}).catch(()=>field('retries').textContent='Comparison unavailable');
