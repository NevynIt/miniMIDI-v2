'use strict';

const sound = (() => {
  const toggle = document.getElementById('sound');
  const tip = document.getElementById('sound-tip');
  const rate = 48000;
  let context, output, current, returnTo;
  const brand = document.querySelector('.brand');
  if (['file:', 'blob:'].includes(location.protocol) && brand.getAttribute('href') === '/minimidi') {
    brand.href = 'https://ai.dweomyr.it/minimidi';
  }

  function state(enabled, message = '') {
    toggle.setAttribute('aria-pressed', enabled);
    toggle.querySelector('span').textContent = enabled ? 'Mute sound' : 'Enable sound';
    tip.textContent = message;
  }

  function stop(button) {
    if (current && (!button || current.button === button)) current.stop();
  }

  function mute(message = '') {
    // Disconnect before stopping. This also cuts any four-ms edit fades.
    output?.disconnect();
    stop();
    context?.close();
    context = output = null;
    returnTo = null;
    state(false, message);
  }

  toggle.onblur = () => {
    returnTo = null;
    tip.textContent = '';
  };
  toggle.onclick = () => {
    if (context) return mute();
    try {
      const session = context = new AudioContext();
      output = session.createGain();
      output.connect(session.destination);
      state(true);
      returnTo?.focus({preventScroll:true});
      session.resume().catch(() => {
        if (context === session) mute('Browser audio is unavailable. Try enabling sound again.');
      });
    } catch {
      mute('This browser could not open audio.');
    }
  };
  window.addEventListener('pagehide', () => mute());

  // A single finite buffer owns the monitor. Enabling it never schedules a note.
  function enabledFor(button) {
    if (!context) {
      returnTo = button;
      tip.textContent = 'Choose Enable sound, then press Play.';
      toggle.focus({preventScroll:true});
    }
    return Boolean(context);
  }

  function play(button, render, {offset = 0, progress, finish} = {}) {
    if (!enabledFor(button)) return;
    stop();
    const pcm = render();
    const buffer = context.createBuffer(1, pcm.length, rate);
    buffer.copyToChannel(pcm, 0);
    const source = context.createBufferSource(), gain = context.createGain();
    source.buffer = buffer;
    source.connect(gain).connect(output);
    const start = context.currentTime;
    const position = () => Math.min(pcm.length, offset + Math.round((context.currentTime - start)*rate));
    let tick;
    function frame() {
      progress(position());
      tick = requestAnimationFrame(frame);
    }
    function done(ended) {
      cancelAnimationFrame(tick);
      current = null;
      button.classList.remove('playing');
      progress?.(ended ? pcm.length : position());
      finish?.();
    }
    current = {button, stop() {
      const now = context.currentTime;
      gain.gain.cancelScheduledValues(now);
      gain.gain.setValueAtTime(gain.gain.value, now);
      gain.gain.linearRampToValueAtTime(0, now + .004);
      source.onended = null;
      source.stop(now + .004);
      done(false);
    }};
    source.onended = () => done(true);
    gain.gain.setValueAtTime(0, start);
    gain.gain.linearRampToValueAtTime(1, start + .004);
    source.start(start, offset / rate);
    button.classList.add('playing');
    if (progress) tick = requestAnimationFrame(frame);
  }

  function preview(anchor, title, caption, render) {
    const row = document.createElement('div'), button = document.createElement('button');
    const hint = document.createElement('span');
    row.className = 'preview';
    hint.id = anchor.id + '-caption';
    hint.textContent = caption;
    button.type = 'button';
    button.id = anchor.id + '-play';
    button.setAttribute('aria-describedby', hint.id);
    const finish = () => { button.textContent = 'Play ' + title; };
    finish();
    button.onclick = () => {
      if (current?.button === button) return stop(button);
      play(button, render, {finish});
      if (current?.button === button) button.textContent = 'Stop ' + title;
    };
    row.append(button, hint);
    const panel = anchor.closest('.r37-panel,article');
    panel.append(row);
    // Edits invalidate the old selection. Never start the replacement implicitly.
    panel.addEventListener('input', () => stop(button));
    panel.addEventListener('click', e => {
      if (e.target.closest('button') && !row.contains(e.target)) stop(button);
    });
    return button;
  }

  // Tuples are onset (s), MIDI key, duration (s), optional peak. Plucked notes
  // keep digital test words and clock levels entirely outside the PCM path.
  function notes(events) {
    const end = Math.max(...events.map(([at,,duration]) => at + duration));
    const pcm = new Float32Array(Math.ceil(end * rate));
    for (const [at, key, duration, level = .18] of events) {
      const step = 2 * Math.PI * 440 * 2 ** ((key - 69) / 12) / rate;
      const start = Math.round(at * rate), length = Math.round((at + duration) * rate) - start;
      for (let j = 0; j < length; ++j) {
        const phase = step * j;
        const edge = Math.min(1, j / 180, (length - j) / 420);
        const fall = Math.exp(-2 * j / length);
        pcm[start + j] += level * edge * fall * (Math.sin(phase) +
          fall * (.31 * Math.sin(2 * phase) + .13 * Math.sin(3 * phase)));
      }
    }
    return pcm;
  }
  return {enabledFor, play, stop, preview, notes};
})();
