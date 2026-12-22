async function rackReplay(encoded, takes) {
  const ui = name => document.getElementById('rack-' + name);
  const buttons = Array.from(ui('grid').querySelectorAll('button'));
  const faults = Array.from(ui('faults').querySelectorAll('button'));
  const labels = [
    'All four parts play together. The reverse leads into the downbeat at one second.',
    'At 1,125 ms one Charlie block arrives late. The receiver substitutes 48 silent frames on both the echo and the return bridge.',
    'Charlie omits the echo from 1,000 to 1,375 ms. The dry hit, octave, reverse and stereo bridge stay intact.',
    'Charlie restarts at 875 ms and loses the captured hit. Alpha rejects the new sender for 250 ms, until the controller approves it.'
  ];
  const tips = [
    'Dry hit, octave, delayed send and reverse. The two independent bridge feeds stay out of this mix.',
    'The dry part comes from the APC Live recording. Listen for the half-second break.',
    'Bravo receives note offsets and velocities. Each attack returns 144 frames later.',
    'Charlie exchanges left and right and returns a single repeat 125 ms after the hit.',
    'Listen from 0.75 seconds for the hit read backwards, ending just before the band returns.',
    'Alpha sends different passages on the left and right. Only the signal arriving at Charlie plays.',
    'Charlie sends an independent stereo reply. Only the signal arriving at Alpha plays.'
  ];
  const colors = ['#cafa81','#90d9f9','#f8c784','#d0b1fd','#d0b1fd','#90d9f9','#d0b1fd'];
  let selected = 0, mode = 0;
  let m;
  try {
    m = await createR120();
  } catch {
    ui('story').textContent = 'This replay needs WebAssembly. Reload the page to try again.';
    return;
  }
  new Uint8Array(m.HEAP16.buffer, m._r120_phrase(), 192000).set(
    Uint8Array.from(atob(encoded), c => c.charCodeAt(0)));
  const tracks = buttons.map((_, n) => new Int16Array(m.HEAP16.buffer, m._r120_stem(n), 192000));
  const preview = sound.preview(ui('story'), 'selection', tips[0], () => {
    const data = tracks[selected];
    return [0,1].map(ch => Float32Array.from({length:96000}, (_, j) => data[2*j+ch]/32768));
  }, frame => {
    const head = ui('head');
    head.hidden = frame >= 96000 || !preview.classList.contains('playing');
    head.style.left = 'calc(var(--label) + (100% - var(--label)) * ' + frame/96000 + ')';
  });

  ui('grid').before(preview.closest('.preview'));

  function chart(canvas, n) {
    // One column per real 48-frame block. Preserve isolated single-sample peaks.
    const data = tracks[n];
    canvas.width = 2000;
    canvas.height = 96;
    const g = canvas.getContext('2d');
    for (let x=0; x<2000; x+=500) {
      g.fillStyle = x===1000 ? '#758365' : '#385048';
      g.fillRect(x,0,2,96);
    }
    for (let ch=0; ch<2; ++ch) {
      const y = ch ? 72 : 24;
      g.fillStyle = '#344a40';
      g.fillRect(0,y,2000,1);
      g.fillStyle = colors[n];
      g.globalAlpha = ch ? .75 : 1;
      for (let x=0; x<2000; ++x) {
        let peak = 0;
        for (let i=96*x+ch; i<96*x+96; i+=2) peak=Math.max(peak,Math.abs(data[i]));
        if (peak) {
          const h = Math.min(23, Math.ceil(peak/290));
          g.fillRect(x,y-h,1,2*h);
        }
      }
      g.globalAlpha = 1;
    }
    const gap = mode===1 ? [1125,1] : mode===2 ? [1000,375] : [875,250];
    if (mode && (n===3 || (mode!==2 && n===6) || (mode===3 && n===4))) {
      g.fillStyle = '#ffb68f26';
      g.fillRect(gap[0],0,gap[1],96);
      g.fillStyle = '#ffb68f';
      g.fillRect(gap[0],0,4,96);
    }
  }

  function solo(stem) {
    sound.stop(preview);
    selected=stem;
    buttons.forEach((b,n) => b.setAttribute('aria-pressed', n===stem));
    ui('story-caption').textContent=tips[stem];
  }
  function render(test) {
    mode=test;
    faults.forEach((b,n) => b.setAttribute('aria-pressed',n===mode));
    m._r120_listen(mode, +ui('route').value);
    buttons.forEach((b,n) => chart(b.querySelector('canvas'),n));
    ui('stats').querySelectorAll('b').forEach((el,n) => {
      const count = m._r120_count(n);
      el.textContent = count + (n===0?'':' ms');
      el.toggleAttribute('data-loss',n===2?count<250:count>0);
    });
    ui('story').textContent = labels[mode];
    solo(selected);
  }
  buttons.forEach((b,n) => b.onclick=() => solo(n));
  faults.forEach((b,n) => b.onclick=() => render(n));
  ui('route').onchange=() => {
    if (selected<5) selected=5;
    render(mode);
  };
  render(0);
  wireReplay(m, takes);
}
