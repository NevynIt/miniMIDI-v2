'use strict';
const el = id => document.getElementById(id);
const show = (id, value) => el(id).textContent = value;
WindowsLab().then(start).catch(() => show('status', 'The example could not load. Check that windows.js is available and reload the page.'));

function start(m) {
  const size = 92160, duration = size / 48000;
  let ctx, gain, source, started, paused = 0, muted, pending = false;
  let planes, frame, envelope;

  function level() {
    el('mute').setAttribute('aria-pressed', muted);
    if (gain) gain.gain.setTargetAtTime(muted ? 0 : el('volume').value / 100, ctx.currentTime, .005);
  }

  function clock() {
    return source ? (ctx.currentTime - started) % duration : paused;
  }

  function cursor() {
    const index = Math.floor(clock() / duration * 16);
    show('beat', 'Step ' + (index + 1) + ' / 16');
    for (const row of ['dry','wet']) {
      Array.from(el(row).children).forEach((bar,i) => bar.classList.toggle('active', i === index));
    }
    if (source) frame = requestAnimationFrame(cursor);
  }

  function halt(pause = false) {
    paused = pause ? clock() : 0;
    if (source) {
      const now = ctx.currentTime;
      const levelNow = envelope.gain.value;
      envelope.gain.cancelScheduledValues(now);
      envelope.gain.setValueAtTime(levelNow, now);
      envelope.gain.linearRampToValueAtTime(0, now + .008);
      source.stop(now + .008);
      source = null;
    }
    cancelAnimationFrame(frame);
    cursor();
    show('play', '▶ Play');
    show('status', pause ? 'Paused' : 'Stopped');
  }

  function play() {
    const buffer = ctx.createBuffer(1, size, 48000);
    const out = buffer.getChannelData(0);
    const dry = !el('solo').checked;
    for (let i = 0; i < size; i++) out[i] = (dry ? planes[i] : 0) + .62 * planes[size+i];
    const offset = clock();
    if (source) halt();
    source = ctx.createBufferSource();
    source.buffer = buffer;
    source.loop = true;
    envelope = ctx.createGain();
    envelope.gain.setValueAtTime(0, ctx.currentTime);
    envelope.gain.linearRampToValueAtTime(1, ctx.currentTime + .008);
    source.connect(envelope).connect(gain);
    started = ctx.currentTime - offset;
    source.start(0, offset);
    show('play', 'Pause');
    show('status', 'Playing · 125 BPM');
    cursor();
  }

  el('play').onclick = async () => {
    if (source) return halt(true);
    if (pending) return;
    pending = true;
    try {
      if (!ctx) {
        ctx = new AudioContext();
        gain = ctx.createGain();
        gain.gain.value = 0;
        gain.connect(ctx.destination);
        level();
      }
      await ctx.resume();
      if (pending && planes) play();
    } catch {
      show('status', 'Audio unavailable. Check your browser audio settings.');
    } finally {
      pending = false;
    }
  };
  el('stop').onclick = () => { pending = false; halt(); };
  el('mute').onclick = () => { muted = !muted; level(); };
  el('volume').oninput = level;

  function render() {
    const steps = Number(el('time').value);
    const edit = el('edit').checked;
    const ptr = m._render(steps, Number(edit));
    el('play').disabled = !ptr;
    for (const id of ['dry','wet']) el(id).replaceChildren();
    if (!ptr) {
      planes = null;
      halt();
      show('route', 'render(5, ' + Number(edit) + ') returned nullptr.');
      show('lag', 'Unavailable');
      show('error', 'This melody supports delays of one to four steps. Select 120–480 ms to enable Play.');
      return;
    }
    planes = m.HEAPF32.slice(ptr / 4, ptr / 4 + 2 * size);
    show('error', '');
    show('lag', steps * 120 + ' ms');
    show('route', 'Write +2 → read 0' + (edit ? ' → edit −1' : '') + ' → read −' + steps * 180 + ' blocks');
    for (let i = 0; i < 32; i++) {
      let sum = 0;
      for (let j = 0; j < 5760; j++) sum += planes[i * 5760 + j] ** 2;
      const bar = document.createElement('i');
      bar.style.setProperty('--height', Math.max(3, Math.sqrt(sum / 5760) * 950) + '%');
      el(i < 16 ? 'dry' : 'wet').append(bar);
    }
    if (source) play();
    else cursor();
  }
  for (const id of ['time','edit','solo']) el(id).onchange = render;

  function inspect(message) {
    show('result', message);
    const line = document.createElement('li');
    line.textContent = m._position() + ' · ' + message;
    el('trace').prepend(line);
    if (el('trace').children.length > 5) el('trace').lastChild.remove();
    show('now', 'Block ' + m._position() + ' · 5 history / 1 now / 2 ahead');
    el('cells').replaceChildren();
    for (let i = -5; i <= 2; i++) {
      const cell = document.createElement('div');
      cell.textContent = i === 0 ? 'Now' : i > 0 ? '+' + i : i;
      if (!i) cell.className = 'present';
      const value = document.createElement('b');
      value.textContent = m._sample(i);
      cell.append(value);
      el('cells').append(cell);
    }
  }

  function restart() {
    el('trace').replaceChildren();
    el('offset').value = -1;
    inspect(m._restart() && m._stamp(2,12000) ? 'edit(+2) wrote 12000' : 'Setup failed. Select Restart track to try again.');
  }
  el('clear').onclick = restart;
  el('advance').onclick = () => inspect(m._step() ? 'advance succeeded' : 'advance failed. Select Restart track to start over.');
  for (const id of ['read','write']) {
    el(id).onclick = () => {
      const n = el('offset').valueAsNumber;
      if (!Number.isInteger(n) || n < -6 || n > 3) return inspect('Enter a whole number from −6 to +3.');
      const write = id === 'write';
      const value = write ? m._stamp(n,-6000) : m._sample(n);
      const rejected = write ? !value : value === 65536;
      inspect((write ? 'edit' : 'read') + '(' + n + ')' +
        (rejected ? ' returned nullptr. Choose an offset from −5 to +2.' : write ? ' wrote −6000' : ' returned sample ' + value));
    };
  }

  function reset() {
    pending = false;
    halt();
    el('time').value = 3;
    el('edit').checked = el('solo').checked = muted = false;
    el('volume').value = 35;
    level();
    render();
    restart();
  }
  show('smallSize', m._small_bytes());
  show('musicSize', m._music_bytes());
  el('reset').onclick = reset;
  reset();
  el('controls').disabled = false;
}
