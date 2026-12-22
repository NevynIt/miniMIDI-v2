function speakerReplay(runs, encoded) {
  const ui = id => document.getElementById('speaker-' + id);
  const bytes = Uint8Array.from(atob(encoded), c => c.charCodeAt(0));
  const view = new DataView(bytes.buffer);
  const original = Float32Array.from({length:bytes.length / 2}, (_, i) =>
    view.getInt16(i * 2, true) / 32768);
  const descriptions = {
    band: 'Play starts with 1 ms of zeros. The next 1,999 blocks carry music. Each block lasts 1 ms.',
    zeros: 'The player writes 200 silent blocks from 640 to 840 ms. Every refill arrives on time. Compare this with Missed refills.',
    late: 'The producer misses 200 refills from 640 to 840 ms. The speaker substitutes zeros. It sounds identical to Written zeros, but the counters tell you what happened.',
    panic: 'Panic cuts the signal at 640 ms. The transfer clears at 840 ms and the speaker stays muted. A fresh Play at 1,240 ms starts with 1 ms of zeros, then the phrase starts over.'
  };
  let pcm;
  const preview = sound.preview(ui('story'), 'phrase',
    'The full phrase plays D4, F4, A4 and C5 over the band. Audio comes from the APC Live digital render.',
    () => pcm, position => {
      ui('head').hidden = position >= pcm.length || !preview.classList.contains('playing');
      ui('head').style.left = (100 * position / pcm.length) + '%';
    });

  function select(name) {
    sound.stop(preview);
    const run = runs[name];
    for (const button of ui('cases').querySelectorAll('button'))
      button.setAttribute('aria-pressed', button.value === name);
    // Reconstruct the verified native transfers. Each entry is one ms.
    pcm = original.slice();
    pcm.fill(0, run.start * 48, run.end * 48);
    if (run.panics) {
      const first = run.end * 48;
      pcm.set(original.subarray(0, pcm.length - first), first);
    }
    const path = [];
    for (let i = 0; i < pcm.length; i += 48) {
      let lo = 0, hi = 0;
      for (let j = i; j < i + 48; ++j) {
        lo = Math.min(lo, pcm[j]);
        hi = Math.max(hi, pcm[j]);
      }
      path.push('M' + (i / 48) + ' ' + Math.round(-380 * hi) + 'V' + Math.round(-380 * lo));
    }
    ui('wave').setAttribute('d', path.join(''));
    const gap = ui('gap');
    gap.hidden = run.start === run.end;
    gap.style.left = run.start / 20 + '%';
    gap.style.width = (run.end - run.start) / 20 + '%';
    gap.firstElementChild.textContent = (run.end - run.start) + ' ms';
    ui('chart').setAttribute('aria-label', 'Two seconds of mono output. ' + descriptions[name]);
    for (const field of ['primes','silence','starved','discarded']) {
      ui(field).textContent = run[field];
      ui(field).toggleAttribute('data-active', run[field] > (field === 'primes' ? 1 : 0));
    }
    ui('story').textContent = descriptions[name];
  }
  for (const button of ui('cases').querySelectorAll('button'))
    button.onclick = () => select(button.value);
  select('panic');
}
