function wireReplay(engine, takes) {
  const ui = name => document.getElementById('wire-' + name);
  const buttons = ui('tests').querySelectorAll('button');
  const rows = ui('tracks').children;
  // Freeze the healthy R120 musical parts before any interactive edits.
  const parts = [1,2,3,4].map(n =>
    new Int16Array(engine.HEAP16.buffer, engine._r120_stem(n), 192000).slice());
  const descriptions = {
    112: 'Charlie stopped at 700 ms. Alpha and Bravo rejected the next 2,300 Charlie blocks. The octave kept playing.',
    113: 'Bravo stopped at 700 ms. Alpha and Charlie rejected the next 2,300 Bravo blocks. The echo kept playing.',
    114: 'Alpha stopped at 700 ms. Both followers detected the lost clock and released their pins.',
    115: 'A new take brought all three parts back. Every receiver accepted all 4,000 blocks on each wire.'
  };
  let ends;
  const preview = sound.preview(ui('story'), 'trial',
    'The measured cut times gate the rack music below. The boards sent digital test patterns.', () =>
      [0,1].map(ch => Float32Array.from({length:96000}, (_, j) => {
        const i = 2*j + ch;
        return ((j < ends[0] ? parts[0][i] : 0) +
                (j < ends[1] ? parts[1][i] : 0) +
                (j < ends[2] ? parts[2][i] + parts[3][i] : 0)) / 32768;
      })));
  function select(n) {
    sound.stop(preview);
    ends = takes[n].map(ms => ms * 48);
    buttons.forEach(b => b.setAttribute('aria-pressed', b.value === n));
    ui('story').textContent = descriptions[n];
    takes[n].forEach((ms,i) => {
      rows[i].querySelector('i').style.width = (ms/20) + '%';
      rows[i].querySelector('output').textContent = ms.toLocaleString('en-US') + ' ms';
    });
  }
  buttons.forEach(b => b.onclick = () => select(b.value));
  select('112');
}
