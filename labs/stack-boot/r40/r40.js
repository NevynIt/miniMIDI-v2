const field = id => document.getElementById(id);
const notes = {
  lost: ['Last page reply', 'The transfer expired', 'No more data arrived after page five. The resident restarted the original program after 1.5 seconds of inactivity.'],
  corrupt: ['Hash rejection', 'A changed byte failed verification', 'The whole-image SHA-256 check caught the change on page 5 (counting from zero). B never armed the candidate.'],
  unapproved: ['Activation rejection', 'Staging did not authorize a boot', 'The bytes matched, but the activation digest did not. The 1.5-second timer returned B to version 1.'],
  failed: ['From trial request', 'Watchdog restored version 1', 'B recorded the trial before entering version 2. A deliberate stall prevented confirmation. The next boot skipped the spent trial.'],
  accepted: ['From activation request', 'Version 2 survived another reset', 'The note check passed and B persisted its confirmation.']
};
fetch('results/cases.json').then(r=>r.json()).then(cases=>{
  const picker = field('attempt');
  function show() {
    const row = cases[picker.selectedIndex];
    const [origin, reason, detail] = notes[row.name];
    field('bytes').textContent = row.pages+' / 16 pages';
    field('send').textContent = row.transfer.toFixed(2)+' ms';
    field('boot').textContent = row.state.replace('_WDT','');
    field('time').textContent = row.response.toFixed(2)+' ms';
    field('origin').textContent = origin;
    field('version').textContent = 'Version '+row.version;
    field('pitch').textContent = row.version===1?'130.8 Hz':'65.4 Hz';
    field('reason').textContent = reason;
    field('detail').textContent = detail + (row.reset?' Second reset report after '+row.reset+' ms.':'');
  }
  picker.onchange = show;
  picker.disabled = false;
  show();
}).catch(()=>field('reason').textContent='Recording unavailable');
