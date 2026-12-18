function makeStage(send, poll, hardware) {
  const $ = (id) => document.getElementById(id);
  const subscribers = [];
  const report = (text) => {
    $('notice').textContent = text;
    $('notice').hidden = !text;
  };
  const sections = [
    'Intro',
    'Intro',
    'All aboard',
    'All aboard',
    'Night run',
    'Night run',
    'Night run',
    'Fill',
    'Breakdown',
    'Breakdown',
    'Return',
    'Return',
    'All aboard',
    'All aboard',
    'Night run',
    'Turnaround',
  ];
  const stations = sections.map((_, n) => {
    const lamp = document.createElement('i');
    lamp.style.setProperty(
      '--tone',
      ['#c9fa79', '#67ddbc', '#88cbf5', '#ffbd74', '#c6abf6', '#88cbf5', '#67ddbc', '#f3a5cc'][n >> 1],
    );
    $('journey').append(lamp);
    return lamp;
  });
  function display(s) {
    const automatic = s?.show[0];
    const n = !s ? -1 : automatic ? Math.floor(s.seq[3] / 16) % 16 : s.seq[3] % 16;
    if (hardware) $('connect').textContent = s ? 'Disconnect' : 'Connect Pico';
    $('manual').disabled = !automatic;
    $('restart').disabled = $('panic').disabled = !s;
    $('section').textContent = !s
      ? 'The show starts on power-up'
      : automatic
        ? 'Auto · ' + sections[n]
        : s.seq[1]
          ? 'Manual · Your mix'
          : 'Manual · Stopped';
    $('pos').textContent = s
      ? (automatic ? 'Bar ' : 'Step ') + String(n + 1).padStart(2, '0') + ' / 16'
      : 'USB · 48 kHz';
    $('guide').textContent = !s
      ? 'Connect to the board in Chrome or Edge. Use Listen to monitor its stereo USB input.'
      : automatic
        ? 'Try a hat roll with Shift-click. Launch a scene or start an overdub to take over.'
        : 'Try scene C for a fill. Bring the band back with B. Restart show resets all edits.';
    stations.forEach((lamp, i) => (lamp.className = i === n ? 'now' : i < n ? 'past' : ''));
    $('metrics').textContent =
      hardware && s
        ? 'Peak µs · audio ' +
          s.show[1] +
          ' / tick ' +
          s.show[2] +
          '   Late ' +
          s.show[3] +
          ' · MIDI drops ' +
          s.show[4] +
          ' · Underruns ' +
          s.show[5]
        : '';
    window.Ensemble.status = s;
    for (const fn of subscribers) fn(s);
  }

  window.Ensemble = {
    active: 'sequencer',
    status: null,
    send,
    report,
    onStatus: (fn) => subscribers.push(fn),
    onPage: () => {},
  };
  for (const [id, cmd] of [
    ['manual', 'manual'],
    ['restart', 'show'],
    ['panic', 'panic'],
  ]) {
    $(id).onclick = async () => {
      if (cmd === 'show' && !confirm('Reload Night Train and clear all edits and takes?')) return;
      try {
        await send(cmd);
        await poll();
      } catch (e) {
        report(e.message);
      }
    };
  }

  // Private to Night Train. The shared Ensemble editor never grabs global shortcuts.
  const held = new Map(),
    keys = 'ASDFGHJK';
  window.addEventListener('DOMContentLoaded', () => {
    document.querySelectorAll('#sq-keys [data-note]').forEach((pad, i) => {
      pad.dataset.shortcut = keys[i];
      pad.setAttribute('aria-keyshortcuts', keys[i]);
    });
  });
  function up(code) {
    const pad = held.get(code);
    if (!pad) return;
    held.delete(code);
    pad.classList.remove('down');
    if (Ensemble.status) send('key 1 ' + pad.dataset.note + ' 0').catch((e) => report(e.message));
  }
  window.addEventListener('keydown', (e) => {
    if (
      e.ctrlKey ||
      e.altKey ||
      e.metaKey ||
      e.repeat ||
      e.target.closest('input,select,textarea,[contenteditable]') ||
      !Ensemble.status ||
      $('sq-controls').disabled
    )
      return;
    const i = keys.indexOf(e.key.toUpperCase());
    if (i < 0 || held.has(e.code)) return;
    e.preventDefault();
    const pad = $('sq-keys').children[i];
    held.set(e.code, pad);
    pad.classList.add('down');
    send('key 1 ' + pad.dataset.note + ' 103').catch((e) => report(e.message));
  });
  window.addEventListener('keyup', (e) => up(e.code));
  window.addEventListener('blur', () => {
    for (const code of held.keys()) up(code);
  });
  return { report, display, $ };
}
