'use strict';
const $ = (id) => document.getElementById(id);
const $$ = (sel) => [...document.querySelectorAll(sel)];
const icons = {
  play: 'M6 4L20 12 6 20Z',
  pause: 'M6 4H10V20H6ZM14 4H18V20H14Z',
  stop: 'M5 5H19V19H5Z',
  step: 'M5 5L15 12 5 19ZM19 5V19',
  record: 'M20 12A8 8 0 1 1 4 12A8 8 0 1 1 20 12',
  down: 'M6 9L12 15 18 9',
  left: 'M15 5L8 12 15 19',
  right: 'M9 5L16 12 9 19',
  disc: 'M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12M15 12A3 3 0 1 1 9 12A3 3 0 1 1 15 12M6 11Q7 7 11 6',
  save: 'M4 4H16L20 8V20H4ZM8 4V10H15V4M8 20V14H16V20',
  folder: 'M3 19V5H10L12 8H21V11M3 19L6 11H22L19 19Z',
  wave: 'M2 12H5M8 6V18M12 3V21M16 8V16M20 10V14',
  help: 'M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12M9 9A3 3 0 1 1 14 11Q12 12 12 14M12 17H12.01',
  capture: 'M9 4H4V9M15 4H20V9M4 15V20H9M15 20H20V15M16 12A4 4 0 1 1 8 12A4 4 0 1 1 16 12',
  arp: 'M2 19H8V14H13V9H18V4H22',
  undo: 'M9 5L3 11 9 17M3 11H14Q21 11 21 19',
  loop: 'M20 9C19 3 9 1 5 7L3 10M3 5V10H8M4 15C5 21 15 23 19 17L21 14M21 19V14H16',
  dice: 'M5 3H19Q21 3 21 5V19Q21 21 19 21H5Q3 21 3 19V5Q3 3 5 3ZM7 7H7.3M17 7H17.3M12 12H12.3M7 17H7.3M17 17H17.3',
  trash: 'M3 6H21M9 6V3H15V6M5 6L6 21H18L19 6M10 10V17M14 10V17',
  midi: 'M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12M6 12H6.5M9 8H9.5M12 6H12.5M15 8H15.5M18 12H18.5M10 21V17H14V21',
  close: 'M6 6L18 18M6 18L18 6',
  grid: 'M3 4H10V11H3ZM14 4H21V11H14ZM3 15H10V21H3ZM14 15H21V21H14Z',
  piano: 'M3 4H21V20H3ZM9 4V20M15 4V20M7 4V12H10M14 4V12H17V4',
  curve: 'M2 17C11 17 9 6 17 6H22M2 14V20M21 3V9',
  scenes: 'M3 4H9V20H3ZM13 4H21V10H13ZM13 14H21V20H13Z',
  events: 'M4 6H5M9 6H20M4 12H5M9 12H20M4 18H5M9 18H20',
  inspect: 'M2 13H6L10 4 14 20 18 11H22',
  kick: 'M2 12H4Q6 -4 9 12T14 12T18 12H22',
  clap: 'M3 8V16M6 5V19M9 3V21M12 7V17M15 5V19M18 8V16M21 10V14',
  hats: 'M3 12L6 6 9 18 12 6 15 18 18 6 21 12',
  rim: 'M2 12H5L7 5 10 19 12 9 14 16 17 12H22',
  bass: 'M2 16V8H9V16H16V8H22',
  pluck: 'M2 16L8 5V16L15 5V16L21 6',
  pad: 'M2 12Q7 1 12 12T22 12M2 17Q7 6 12 17T22 17',
  lead: 'M2 16L7 6 12 16 17 6 22 16',
};
function icon(k) {
  return `<svg viewBox="0 0 24 24" fill="${['play', 'stop', 'step', 'record', 'pause'].includes(k) ? 'currentColor' : 'none'}" stroke="currentColor" stroke-width="${k === 'dice' ? 2.4 : 1.75}" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="${icons[k]}"/></svg>`;
}
$$('[data-icon]').forEach((el) => el.insertAdjacentHTML('afterbegin', icon(el.dataset.icon)));
const names = ['Kick', 'Clap', 'Hats', 'Rim', 'Bass', 'Pluck', 'Pad', 'Lead'];
const tones = ['#ff836f', '#ffb467', '#f6d76d', '#aedd86', '#62e6c6', '#68c5ff', '#b29aff', '#ef95c8'];
const defaults = [36, 38, 42, 50, 36, 60, 55, 72],
  letters = 'ABCDEFGH',
  pages = ['Steps', 'Piano roll', 'Automation', 'Scenes', 'Events', 'Inspector'];
const PPQ = 2880000,
  STEP = 720000,
  BAR = PPQ * 4,
  Hz = 48000;
const keys = 'awsedftgyhujkolp;',
  portNames = ['clip', 'arp', 'echo', 'CC', 'live', 'cue'];
const statusNames = [
  'Applied',
  'Queued',
  'Cancelled',
  'Check the values',
  'Storage full',
  'Nothing to use here yet',
  'Choose a free slot or finish the take',
  'Play two full bars first',
  'History full · try a sparser take',
];
const note = (n) =>
  ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][n % 12] + (Math.floor(n / 12) - 1);
const choose = (arr, a) =>
  arr.map((x, i) => `<option value="${i}" ${i == a ? 'selected' : ''}>${x}</option>`).join('');
const label = (s, html) => `<label class="labelled"><span>${s}</span>${html}</label>`;
const pad = (n) => String(n).padStart(2, '0'),
  cap = (n, a, b) => Math.max(a, Math.min(b, n));
const labels = (name, id, choices, sel) => label(name, `<select id="${id}">${choose(choices, sel)}</select>`);
const numeric = (name, id, value, min = 0, max = 127) =>
  label(
    name,
    `<div class="read"><input type="number" id="${id}" aria-label="${name}" min="${min}" max="${max}" value="${value}"></div>`
  );
const slider = (name, id, value, min = 0, max = 127) =>
  label(
    name,
    `<div class="read"><input type="range" id="${id}" aria-label="${name}" min="${min}" max="${max}" value="${value}"><b>${value}</b></div>`
  );
let timer;
function toast(msg) {
  $('toast').textContent = msg;
  clearTimeout(timer);
  timer = setTimeout(() => ($('toast').textContent = ''), 2400);
}
function ask(html) {
  $('dialog').innerHTML = html;
  if (!$('modal').open) $('modal').showModal();
}
$('close').onclick = () => $('modal').close();
$('modal').onclick = (e) => {
  if (e.target === $('modal')) $('modal').close();
};
function confirmAction(title, text, go) {
  ask(`<h2>${title}</h2><p>${text}</p><button class="lit" id="confirm">Continue</button>`);
  $('confirm').onclick = () => {
    $('modal').close();
    go();
  };
}
let core,
  S,
  ctx,
  audio,
  midiInput,
  midiOutput,
  anchor = 0,
  lastPaint = 0,
  lastFeed = 0,
  mode = 0,
  track = 4,
  slot = 0,
  page = 0,
  stepAt = 0,
  rowId = 0,
  oct = 3,
  arpOn = false,
  chainMode = false,
  chainList = [],
  recordRoute = 0,
  follow = true;
let inputDevice,
  externalClock = false,
  midiThrough = false,
  viewDirty = false;
let score = [],
  feed = [],
  heldKeys = new Map(),
  sessionChanged = false;
let columns = innerWidth <= 660 ? 8 : 16;
const call = (engine, line, mode = 1) => engine.ccall('run', 'string', ['string', 'number'], [line, mode]);
const pattern = (tr = track, s = slot) => S.patterns[tr * 8 + s];
const current = (tr = track, s = slot) => S.rows.filter((r) => r[1] === tr && r[2] === s);
const selectedRow = () => S.rows.find((r) => r[0] === rowId && r[1] === track && r[2] === slot);
const slotName = (tr = track, s = slot) => names[tr] + ' ' + letters[s];
function remember(line) {
  if (line === 'state' || !/^[a-z]+( -?\d{1,10})*$/.test(line)) return;
  if (line.startsWith('advance ')) {
    if (score.length && score.at(-1).startsWith('advance ')) {
      let n = +line.slice(8) + Number(score.at(-1).slice(8));
      if (n <= Hz * 60) {
        score[score.length - 1] = 'advance ' + n;
        return;
      }
    }
  } else if (
    !['play', 'stop', 'pause', 'step', 'panic', 'one', 'load', 'in'].includes(line.split(' ')[0]) ||
    S?.time[6] >= 0
  )
    sessionChanged = true;
  score.push(line);
}

// The destination is a separate, deliberately small stand-in for an audio recorder.
// It can start at the next 48-frame boundary or decline the request.
let looperFull = false,
  looperAck = '',
  lateWindow = '';
function cueDestination(event) {
  const frame = event[0],
    id = event[8];
  const actual = Math.ceil(frame / 48) * 48;
  looperAck =
    'Cue #' +
    id +
    ' at ' +
    frame +
    (looperFull
      ? ' · rejected, storage full'
      : ' · starts ' + actual + ' (+' + (actual - frame) + ' frames)');
  toast(looperAck);
}
function action(line, full = 1) {
  const res = JSON.parse(call(core, line, full));
  remember(line);
  const before = S;
  S = Object.assign({}, S, res);
  if (res.result[0] >= 3) toast(statusNames[res.result[0]]);
  for (const event of res.out) {
    const [f, , tr, port, status, a, b] = event;
    const when = anchor + f / Hz;
    if (audio) audio.send(event, when);
    if (midiOutput && port !== 5) {
      try {
        midiOutput.send(
          [status, a, b].slice(0, status >= 248 ? 1 : [192, 208].includes(status & 240) ? 2 : 3),
          performance.now() + Math.max(0, 1000 * (when - ctx.currentTime))
        );
      } catch {}
    }

    if (port === 5) cueDestination(event);
  }
  if (res.out.length || res.notices.length) {
    const additions = [...res.out.slice(-180), ...res.notices.map((x) => ['ack', ...x])];
    const stamp = (e) => (e[0] === 'ack' ? e[1] : e[0]);
    feed.push(...additions.sort((a, b) => stamp(a) - stamp(b)));
    feed = feed.slice(-200);
  }
  if (
    before &&
    (mode === 0 || mode === 3) &&
    before.heads.some((h, i) => h[0] !== S.heads[i][0] || h[1] !== S.heads[i][1] || h[4] !== S.heads[i][4])
  )
    viewDirty = true;
  if (before && before.heads[track][0] !== S.heads[track][0] && follow) {
    slot = S.heads[track][0];
    rowId = 0;
    page = 0;
    viewDirty = true;
  }
  if (
    before &&
    (S.time[6] !== before.time[6] ||
      (before.pending.some((p) => p[1] === 7) && before.pending.length !== S.pending.length))
  )
    viewDirty = true;
  return res.result;
}
const send = (name, ...args) => action([name, ...args].join(' '));
function request(op, t = track, s = slot, when = 0, after = 0, ...data) {
  return send('request', op, t, s, when, after, ...data);
}
function enable() {
  if (!ctx) {
    ctx = LabSound.context();
    audio = new Monitor(ctx, LabSound.output);
    anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
    volume();
  }
  if (ctx.state === 'suspended') ctx.resume();
}
function flush() {
  if (!ctx || ctx.state !== 'running') return;
  // Short, half-open service windows. JS never calculates a sequence step or a note time.
  const need = Math.floor((ctx.currentTime + 0.024 - anchor) * Hz) - S.time[0];
  if (need <= 0) return;
  if (need > Hz * 0.25) anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
  const frames = need > Hz * 0.25 ? 432 : need;
  const live =
    S.time[3] ||
    S.voices.length ||
    S.due.length ||
    S.time[7] ||
    arpOn ||
    externalClock ||
    S.pending.some((p) => p[4] === -1);
  if (!live) {
    anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
    return;
  }
  action('advance ' + frames, 0);
  if (recordRoute === 1 && S.time[6] >= 0 && S.out.some((o) => o[3] === 1)) viewDirty = true;
}
function refresh() {
  action('state');
  viewDirty = false;
  draw();
}

function run() {
  enable();
  flush();
  if (S.time[3]) send('pause');
  else send('play');
  refresh();
}
function stop() {
  flush();
  for (const n of [...heldKeys.keys()]) keyUp(n);
  send('stop');
  refresh();
}
function load(i) {
  if (audio) audio.kill();
  track = i === 4 || i === 5 ? 5 : 4;
  slot = page = stepAt = rowId = 0;
  mode = 0;
  follow = true;
  arpOn = false;
  chainMode = false;
  recordRoute = 0;
  chainList = [];
  sceneEdit = 0;
  looperAck = lateWindow = '';
  feed = [];
  score = [];
  heldKeys.clear();
  sessionChanged = false;
  action('load ' + i + ' 71');
  $('song').value = i;
  oct = Math.floor(defaults[track] / 12) - 1;
  rowId = current()[0]?.[0] || 0;
  sessionChanged = false;
  viewDirty = false;
  if (ctx) anchor = ctx.currentTime + 0.015;
  draw();
}
function select(tr, s, launch = false) {
  track = tr;
  slot = s;
  follow = s === S.heads[track][0] || launch;
  page = 0;
  stepAt = 0;
  rowId = current()[0]?.[0] || 0;
  oct = Math.floor(defaults[tr] / 12) - 1;
  chainList = [];
  draw();
}
function changeMix(i, value, tr = track) {
  const m = S.mix[tr].slice();
  m[i] = +value;
  send('mix', tr, ...m);
}
function gridEvents(tr, s, n, key) {
  return current(tr, s).filter(
    (r) =>
      r[3] >= n * STEP &&
      r[3] < (n + 1) * STEP &&
      (r[5] & 240) === 144 &&
      r[7] &&
      (key == null || key === r[6])
  );
}
function defaultRow() {
  return [
    0,
    track,
    slot,
    stepAt * STEP,
    Math.round(STEP * 0.75),
    144 + track,
    defaults[track],
    100,
    track + 1,
    100,
    1,
    1,
    0,
  ];
}
function writeRow(r) {
  const a = send(r[0] ? 'edit' : 'put', r[0] || r[1], ...r.slice(2, 12));
  if (a[0] === 0) rowId = a[1];
}
function toggle(tr, n, key, focus) {
  enable();
  flush();
  let s = tr === track ? slot : S.heads[tr][0];
  if (n * STEP >= pattern(tr, s)[0]) return;
  const hits = gridEvents(tr, s, n, key);
  if (track !== tr) {
    oct = Math.floor(defaults[tr] / 12) - 1;
    follow = true;
  }
  track = tr;
  slot = s;
  stepAt = n;
  if (hits.length) {
    rowId = hits[0][0];
    if (!focus) {
      send('erase', rowId);
      rowId = hits[1]?.[0] || 0;
    }
  } else {
    rowId = 0;
    let r = defaultRow();
    if (key != null) r[6] = key;
    writeRow(r);
    if (!S.time[3]) audition(r[6], tr);
  }
  draw();
}
function moveHit(row, n, key) {
  if (!row || n < 0 || !Number.isInteger(n)) return;
  const [id, tr, s] = row;
  const tick = n * STEP + (row[3] % STEP);
  if (tick >= pattern(tr, s)[0]) {
    toast('Move inside this pattern');
    draw();
    return;
  }
  track = tr;
  slot = s;
  stepAt = n;
  page = Math.floor(n / columns);
  const hit = row.slice();
  hit[3] = tick;
  if (key != null) hit[6] = key;
  writeRow(hit);
  draw();
}
function audition(n, tr) {
  // Preview is local to the monitor. It must not enter the score, recorder or MIDI output.
  const at = ctx.currentTime;
  audio.send([0, 0, tr, 4, 144 + tr, n, 102, 254], at);
  audio.send([0, 0, tr, 4, 128 + tr, n, 0, 254], at + 0.175);
}
function trackName(tr) {
  let m = S.mix[tr];
  return `<div class="track ${tr === track ? 'current' : ''}" data-track="${tr}" style="--tone:${tones[tr]}">
 <button class="name" title="Select ${names[tr]}" data-tr="${tr}">${icon(names[tr].toLowerCase())}${names[tr]}</button>${[5, 6].map((k, i) => `<button class="ms ${m[k] ? 'active' : ''}" aria-label="${i ? 'Solo' : 'Mute'} ${names[tr]}" aria-pressed="${!!m[k]}" data-m="${tr},${k}">${'MS'[i]}</button>`).join('')}</div>`;
}
function groups(fn) {
  let s = '<div class="pads grid">';
  for (let k = 0; k < columns; k += 4) {
    s += '<div class="chunk">';
    for (let n = k; n < k + 4; n++) s += fn(page * columns + n);
    s += '</div>';
  }
  return s + '</div>';
}
function ruler() {
  let max =
    mode === 0 ? Math.max(...S.heads.map((h, i) => pattern(i, i === track ? slot : h[0])[0])) : pattern()[0];
  let count = Math.ceil(max / (columns * STEP));
  page = cap(page, 0, count - 1);
  return `<div class="matrix legend"><div class="lane-title">${mode === 0 ? 'TRK' : ''}<span class="paging"><button class="flat" data-page="-1" aria-label="Previous steps" ${page <= 0 ? 'disabled' : ''}>${icon('left')}</button>${page + 1}/${count}<button class="flat" data-page="1" aria-label="Next steps" ${page + 1 >= count ? 'disabled' : ''}>${icon('right')}</button></span></div>${groups((n) => `<button title="Seek to step ${n + 1}" class="flat ${n % 4 ? '' : 'strong'}" data-seek="${n}">${pad(n + 1)}</button>`)}</div>`;
}
function cell(tr, s, n, key) {
  let hits = gridEvents(tr, s, n, key),
    r = hits[0],
    on = !!r;
  let tied =
    key != null && current(tr, s).some((v) => v[6] === key && v[3] < n * STEP && v[3] + v[4] > n * STEP);
  let muted = r && r[12] && S.passes.find((p) => p[0] === r[12])?.[4];
  let cc =
    key == null && !r && current(tr, s).some((r) => (r[5] & 240) === 176 && Math.floor(r[3] / STEP) === n);
  let caption =
    hits.length > 1 ? '×' + hits.length : r?.[10] > 1 ? '×' + r[10] : r && r[9] < 100 ? '%' : cc ? 'CC' : '';
  return `<button ${n * STEP >= pattern(tr, s)[0] ? 'disabled' : ''} class="pad ${on ? 'on' : ''} ${tied ? 'tail' : ''} ${muted ? 'off' : ''} ${track === tr && r && rowId === r[0] ? 'chosen' : ''}" aria-label="${names[tr]} step ${n + 1}${key != null ? ' ' + note(key) : ''}" aria-pressed="${on}" data-cell="${tr},${n}${key == null ? '' : ',' + key}" data-pos="${tr}-${n}" style="--vol:${on ? 56 + r[7] * 0.34 : 0}%;--bar:${on ? r[7] * 0.58 : 0}%" title="${on ? note(r[6]) + ' · ' + r[7] + ' · Shift-click to edit' : 'Add note'}"><em>${caption}</em></button>`;
}
function steps() {
  const solo = S.mix.some((m) => m[6]);
  return `<div class="bank">${ruler()}${names
    .map((name, tr) => {
      const s = tr === track ? slot : S.heads[tr][0];
      const dim = S.mix[tr][5] || (solo && !S.mix[tr][6]) || !S.heads[tr][1];
      return `<div class="matrix ${dim ? 'dim' : ''}" style="--tone:${tones[tr]}">${trackName(tr)}${groups((n) => cell(tr, s, n))}</div>`;
    })
    .join('')}</div>`;
}
function piano() {
  const root = cap(12 * (oct + 1), 0, 103);
  let html = ruler();
  for (let k = root + 24; k >= root; k--) {
    html += `<div class="matrix" style="--tone:${tones[track]}"><button class="keyname ${note(k).includes('♯') ? '' : 'flat'}" data-hear="${k}">${note(k)}</button>${groups((n) => cell(track, slot, n, k))}</div>`;
  }
  return `<div class="extra"><div class="row"><h3>${slotName()} · Notes</h3><span class="hint">Stack notes for chords. Shift-click or hold a note to edit it.</span></div><div class="roll">${html}</div></div>`;
}
function automation() {
  const p = pattern(),
    values = p.slice(7);
  return `<div class="extra">
 <div class="row"><h3>${slotName()} · CC ${p[3]}</h3><div class="cluster">
 <button id="envelope" class="${p[5] ? 'lit' : ''}">${p[5] ? 'Enabled' : 'Disabled'}</button>
 <button id="linear">${p[6] ? 'Linear' : 'Stepped'}</button>
 <button data-form="0">Rise</button><button data-form="1">Wave</button><button data-form="2">Reset</button></div></div>
 <div class="envelope">${values.map((v, i) => `<div class="slider" data-point="${i}" tabindex="0" role="slider" aria-label="Point ${i + 1}" aria-valuenow="${v}" aria-valuemin="0" aria-valuemax="127"><b style="height:${(100 * v) / 127}%"></b><span>${v}</span></div>`).join('')}</div>
 <div class="hint">Draw across the bars. The shape loops with this pattern. Try CC 74 for brightness or CC 7 for level.</div>
 <div class="cluster">${numeric('CC number', 'cc', p[3])}${numeric('Channel', 'channel', p[4] + 1, 1, 16)}<span class="right mono" id="ccvalue"></span></div></div>`;
}
let sceneEdit = 0;
function scenes() {
  let occupied = new Set(S.rows.map((r) => r[1] * 8 + r[2]));
  let grid = `<div class="scene"><span class="label">Scenes</span>${[...letters].map((s, i) => `<button data-scene="${i}" title="Launch scene ${s}">${icon('play')} ${s}</button>`).join('')}`;
  for (let tr = 0; tr < 8; tr++) {
    grid += trackName(tr);
    const h = S.heads[tr];
    for (let i = 0; i < 8; i++) {
      const filled = occupied.has(tr * 8 + i) || pattern(tr, i)[5];
      grid += `<button data-slot="${tr},${i}" title="${slotName(tr, i)}" style="--tone:${tones[tr]}" class="cell ${h[1] && h[0] === i ? 'running' : filled ? 'has' : ''} ${h[4] === i ? 'pending' : ''} ${track === tr && slot === i ? 'selected' : ''}">${h[1] && h[0] === i ? '▶ ' : ''}${filled || h[0] === i ? letters[i] : '+'}</button>`;
    }
  }
  const chain = chainMode ? chainList : S.heads[track].slice(11);
  return `<div class="extra"><div class="row"><div class="cluster"><button data-new="copy">Duplicate</button><button data-new="silent">Capture only</button><button id="sequence" class="${chainMode ? 'lit' : ''}">${chainMode ? 'Play chain' : 'Chain'}</button>
 <span class="mono">${chain.map((i) => letters[i]).join(' › ')}</span></div>
 <button id="configure">Edit scene ${letters[sceneEdit]}</button></div>${grid}</div>
 <span class="hint">${chainMode ? 'Choose slots on ' + names[track] + ', then Play chain. Up to eight, including repeats.' : 'Tap a pattern to launch it. Shift-click to edit silently. Top row launches scenes. Empty slots launch silence.'}</span></div>`;
}
function midiName(status, k, v) {
  return (status & 240) === 144 && v
    ? 'On  ' + note(k) + ' ' + v
    : (status & 240) === 128 || ((status & 240) === 144 && !v)
      ? 'Off ' + note(k)
      : (status & 240) === 176
        ? 'CC ' + k + ' → ' + v
        : status.toString(16) + ' ' + k + ' ' + v;
}
function rawView() {
  const r = selectedRow() || defaultRow(),
    array = current().sort((a, b) => a[3] - b[3]);
  return `<div class="extra"><div class="row"><h3>${slotName()} · ${array.length} events</h3><span class="hint">Tick positions · 2,880,000 per beat. A gate of zero keeps a literal MIDI message.</span></div>
 <div class="events">${array.map((a) => `<button class="${r[0] === a[0] ? 'chosen' : ''}" data-row="${a[0]}">${String(a[3]).padStart(10, '0')} &nbsp; ${midiName(a[5], a[6], a[7])} &nbsp; ch ${1 + (a[5] & 15)} · source ${a[8]} ${a[4] ? ' · gate ' + a[4] : ''} ${a[12] ? ' · pass ' + a[12] : ''}</button>`).join('') || 'Add a note or MIDI message below.'}</div>
 <div class="settings">${numeric('Tick', 'raw3', r[3], 0, PPQ * 256 - 1)}${numeric('Gate ticks', 'raw4', r[4], 0, PPQ * 256)}${numeric('Status', 'raw5', r[5], 128, 255)}${numeric('Data 1', 'raw6', r[6])}${numeric('Data 2', 'raw7', r[7])}${numeric('Source', 'raw8', r[8], 0, 255)}
 <button data-raw="on">On</button><button data-raw="off">Off</button><button data-raw="cc">CC</button>
 <button id="addmsg">Insert</button><button class="lit" id="savemsg" ${r[0] ? '' : 'disabled'}>Apply</button><button id="erase" ${r[0] ? '' : 'disabled'}>Delete</button></div></div>`;
}
function inspector() {
  return `<div class="extra"><div class="row"><h3>Event monitor</h3>
 <div class="cluster"><button id="one">This is one</button><button id="cue" title="Simulated audio destination">Cue looper</button><button id="full" aria-pressed="${looperFull}">${looperFull ? 'Full' : 'Space free'}</button><button id="stall" title="Service 120 ms in one call">+120 ms</button><button id="trace">Export log</button></div></div>
 <div class="settings">${numeric('Seek to step', 'seek', Math.floor(S.time[1] / STEP) + 1, 1, 100000)}<button id="jump">Go</button>${numeric('Clock BPM', 'extbpm', 124, 20, 300)}<button id="pulses">Send 24 pulses</button><button id="ccsend">Send CC 74</button><span id="liveinfo" class="mono"></span></div>
 <div class="logcols"><div><div class="label">Output · newest first</div><div class="feed" id="log"></div></div><div><div class="label">Pending · releases · next notes</div><div class="feed" id="queue"></div></div></div>
 <div id="delivery" class="hint"></div><div id="metrics" class="mono"></div><div id="active" class="hint"></div></div>`;
}
function updateInspector() {
  $('log').innerHTML =
    feed
      .slice(-80)
      .reverse()
      .map(
        (e) =>
          `<div>${e[0] === 'ack' ? e[1] + '   #' + e[3] + ' ' + statusNames[e[2]] : String(e[0]).padStart(9) + '  ' + names[e[2]].padEnd(5) + ' ' + portNames[e[3]].padEnd(5) + ' ' + midiName(e[4], e[5], e[6]) + ' s' + e[7]}</div>`
      )
      .join('') || 'Press Play to trace the output.';
  let q = S.pending.map(
    (p) =>
      `<div>#${p[0]} ${['Launch', 'Scene', 'Stop track', 'Stop', 'Play', 'Dub', 'End', 'Sync', 'Send', 'Cue', 'One'][p[1]]} ${slotName(p[2], p[3])} · ${p[4] >= 0 ? 'bar ' + (p[4] / BAR + 1) : 'frame ' + p[5]} <button data-cancel="${p[0]}">Cancel</button></div>`
  );
  q.push(
    ...S.due.slice(0, 40).map((d) => `<div>+${d[0]}t  ${names[d[1]]} ${midiName(...d.slice(3, 6))}</div>`)
  );
  S.heads.forEach((h, i) => {
    if (h[5] >= 0) q.push(`<div>Next  ${names[i]}  ${midiName(...h.slice(6, 9))} +${h[5]}t</div>`);
  });
  $('queue').innerHTML = q.join('') || 'No pending steps.';
  $('liveinfo').textContent = 'Frame ' + S.time[0] + ' · ' + S.time[1] + ' ticks';
  const a = S.stats;
  $('delivery').textContent = [looperAck || 'Simulated audio looper · next 48-frame boundary', lateWindow]
    .filter(Boolean)
    .join('   /   ');
  $('metrics').textContent =
    `${a[0]} sent · ${a[11]}/1536 rows · ${a[6]} peak queue · ${a[7]} peak notes · ${a[2]} overflow · ${a[4]} cancelled · ${a[3]} late · seed ${S.time[8]}`;
  $('active').textContent =
    'Active notes   ' + (S.voices.map((v) => names[v[0]] + ' ' + note(v[4])).join('  ·  ') || '—');
}
function editor() {
  const r = selectedRow() || defaultRow(),
    m = S.mix[track],
    p = pattern();
  const n = Math.floor(r[3] / STEP) + 1;
  const controls = mode === 0 || mode === 1;
  $('edit').innerHTML =
    (controls
      ? `<div class="stepnum"><label class="label">Step <input id="move" type="number" title="Move the selected hit" aria-label="Move to step" value="${n}" min="1" max="${Math.ceil(p[0] / STEP)}" ${r[0] ? '' : 'disabled'}></label>${note(r[6])} ${r[0] ? '' : '+'}</div>${slider('Velocity', 'vel', r[7], 1, 127)}${slider('Gate %', 'gate', Math.round((r[4] * 100) / STEP), 0, 400)}${slider('Nudge %', 'offset', Math.round(((r[3] % STEP) * 100) / STEP), 0, 99)}${slider('Chance', 'chance', r[9], 0, 100)}${numeric('Hits', 'reps', r[10], 1, 8)}${numeric('Every', 'every', r[11], 1, 64)}<div class="divider"></div>`
      : `<span class="pill"><b></b>${slotName()}</span>`) +
    numeric('Steps', 'length', +(p[0] / STEP).toFixed(2), 1, 1024) +
    labels('Direction', 'direction', ['Forward', 'Reverse', 'Bounce'], m[4]) +
    labels('Speed', 'speed', ['½ ×', '1 ×', '2 ×'], m[3] + 1) +
    `<button id="trackopt" class="right" title="Pattern and performance settings">Track…</button>`;
}
function takes() {
  const passes = S.passes.filter((p) => p[2] === track && p[3] === slot);
  const free = pattern()[2];
  $('takes').innerHTML =
    (free
      ? `<span class="pill">Free · ${(free / Hz).toFixed(2)} s</span>${numeric('Beats', 'beats', Number.isInteger(pattern()[0] / PPQ) ? pattern()[0] / PPQ : 8, 1, 256)}<button id="count">Set beats</button><button id="match">Set tempo</button><button id="sync">Sync next bar</button>`
      : '') +
    (passes.length
      ? '<span class="label">Passes</span>' +
        passes
          .map(
            (p, i) =>
              `<button class="${p[4] ? '' : 'on'}" data-pass="${p[0]}" title="Overdub ${p[1]} · click to toggle">${p[4] ? 'Muted' : 'Pass'} ${i + 1}</button>`
          )
          .join('')
      : '');
}
function keyboard() {
  let w = 0,
    white = '',
    black = '';
  for (let i = 0; i <= 24; i++) {
    let n = (oct + 1) * 12 + i,
      sharp = note(n).includes('♯');
    const html = `<button class="key ${sharp ? 'black' : ''}" style="--pos:${(w / 15) * 100}%" data-key="${n}" aria-label="${note(n)}" title="${note(n)}"><span>${keys[i]?.toUpperCase() || (n % 12 === 0 ? note(n) : '')}</span></button>`;
    if (sharp) black += html;
    else {
      w++;
      white += html;
    }
  }
  $('keyboard').innerHTML = white + black;
  $('oct').textContent = 'C' + oct;
}
function workspace() {
  let saved = document.querySelector('.roll')?.scrollTop;
  let offset = document.querySelector('.events')?.scrollTop;
  $('workspace').innerHTML = [steps, piano, automation, scenes, rawView, inspector][mode]();
  if (mode === 1) document.querySelector('.roll').scrollTop = saved ?? 280;
  if (mode === 4) document.querySelector('.events').scrollTop = offset || 0;
  if (mode === 5) updateInspector();
}
function draw() {
  viewDirty = false;
  if (!S) return;
  document.documentElement.style.setProperty('--accent', tones[track]);
  document.documentElement.style.setProperty('--groups', columns / 4);
  $('tabs').innerHTML = pages
    .map(
      (v, i) =>
        `<button data-tab="${i}" class="${i === mode ? 'active' : ''}">${icon(['grid', 'piano', 'curve', 'scenes', 'events', 'inspect'][i])}${v}</button>`
    )
    .join('');
  const tabs = $('tabs'),
    tab = tabs.querySelector('.active');
  const dx = tab.getBoundingClientRect().left - tabs.getBoundingClientRect().left;
  if (dx < 0) tabs.scrollLeft += dx;
  else if (dx + tab.offsetWidth > tabs.clientWidth)
    tabs.scrollLeft += dx + tab.offsetWidth - tabs.clientWidth;
  $('selected').innerHTML =
    icon(names[track].toLowerCase()) + slotName() + '<span>CH ' + (track + 1) + '</span>';
  $('swing').value = S.mix[track][2];
  $('order').selectedIndex = S.arp[3];
  $('interval').value = S.arp[0];
  $('arp').classList.toggle('lit', arpOn);
  $('dub').classList.toggle('hot', S.time[6] >= 0 && !S.time[7]);
  $('dub').innerHTML = icon('record') + (S.time[6] >= 0 && !S.time[7] ? 'End take' : 'Overdub');
  $('free').classList.toggle('hot', !!S.time[7]);
  $('free').innerHTML = icon('loop') + (S.time[7] ? 'Close loop' : 'Free loop');
  workspace();
  editor();
  takes();
  keyboard();
  paint(true);
}
let oldPlaying = null;
function paint(force = false) {
  const t = S.time,
    heads = S.heads;
  if (document.activeElement !== $('tempo')) $('tempo').value = +(t[2] / 1000).toFixed(1);
  if (oldPlaying !== t[3] || force) {
    oldPlaying = t[3];
    $('play').innerHTML = icon(t[3] ? 'pause' : 'play');
    $('play').setAttribute('aria-label', t[3] ? 'Pause' : 'Play');
  }
  $('clock').textContent = ['Internal', 'External', 'Freewheel'][t[5]];
  $('counter').textContent =
    pad(Math.floor(t[1] / BAR) + 1) +
    '.' +
    (1 + Math.floor((t[1] % BAR) / PPQ)) +
    '.' +
    pad(1 + Math.floor((t[1] % PPQ) / STEP));
  $$('#beatLights i').forEach((el, i) => el.classList.toggle('on', Math.floor((t[1] % BAR) / PPQ) === i));
  $$('.here').forEach((el) => el.classList.remove('here'));
  const index = (tr) => Math.floor(heads[tr][2] / STEP);
  if (t[3] || t[4]) {
    if (mode < 2) {
      for (let j = 0; j < 8; j++)
        if (heads[j][1] && (track !== j || slot === heads[j][0]))
          $$(`[data-pos="${j}-${index(j)}"]`).forEach((el) => el.classList.add('here'));
      document.querySelector(`[data-seek="${index(track)}"]`)?.classList.add('here');
    }
    if (mode === 2) {
      let i = Math.floor((heads[track][2] / pattern()[0]) * 16) % 16;
      document.querySelector(`[data-point="${i}"]`)?.classList.add('here');
      $('ccvalue').textContent = 'Point ' + (i + 1) + ' · ' + pattern()[7 + i];
    }
  }
  let voices = new Set(S.voices.filter((v) => v[0] === track).map((v) => v[4]));
  $$('.key').forEach((el) => {
    let k = +el.dataset.key;
    el.classList.toggle('active', voices.has(k));
    el.classList.toggle('held', heldKeys.has(k));
    el.classList.toggle('preview', !!t[3] && heads[track][7] === k && (heads[track][6] & 240) === 144);
  });
  $$('[data-track]').forEach((el) =>
    el.querySelector('.name').classList.toggle(
      'blink',
      S.voices.some((v) => v[0] === +el.dataset.track)
    )
  );
  let pending = heads.filter((h) => h[4] !== -3).length;
  $('status').textContent =
    t[6] >= 0
      ? `Recording ${names[t[6]]} · ${t[7] ? 'free first take' : 'overdub'}`
      : pending
        ? pending + ' changes queued · next bar'
        : t[3]
          ? `Playing · ${S.voices.length} active · ${S.stats[0]} events`
          : t[4]
            ? 'Paused · Space to resume'
            : 'Ready · Press Space to play';
  if (mode === 5 && performance.now() - lastFeed > 160) {
    updateInspector();
    lastFeed = performance.now();
  }
}
function meter() {
  const el = $('scope'),
    pen = el.getContext('2d'),
    h = el.height;
  pen.clearRect(0, 0, el.width, h);
  pen.strokeStyle = '#76e8c1';
  pen.lineCap = 'round';
  pen.lineWidth = 3.7;
  const samples = new Float32Array(1024);
  if (audio) audio.meter.getFloatTimeDomainData(samples);
  pen.beginPath();
  for (let i = 0; i < 54; i++) {
    let peak = 0;
    for (let j = 0; j < 18; j++) peak = Math.max(peak, Math.abs(samples[i * 18 + j]));
    const a =
      audio && S?.time[3]
        ? 1 + Math.min(38, peak * 62)
        : 2 + (Math.sin(i * 0.42) ** 2 * 0.5 + 0.5) * (Math.cos(i * 1.77) ** 2 * 21 + 6);
    pen.moveTo(3 + i * 7, h / 2 - a);
    pen.lineTo(3 + i * 7, h / 2 + a);
  }
  pen.stroke();
}
function ui(now) {
  if (S && now - lastPaint > 33) {
    if (viewDirty) {
      refresh();
    } else if (S.time[3] || S.voices.length || arpOn || externalClock || S.time[7] || mode === 5) paint();
    meter();
    lastPaint = now;
  }
  requestAnimationFrame(ui);
}
function setCurve(values, options = {}) {
  const p = pattern().slice();
  for (let [k, v] of Object.entries(options)) p[k] = v;
  send('curve', track, slot, ...p.slice(3, 7), ...values);
}
function updateRaw() {
  let row = [...(selectedRow() || defaultRow())];
  for (let k = 3; k <= 8; k++) row[k] = +$(`raw${k}`).value;
  if (!row[4]) row[10] = 1;
  return row;
}
function editScene() {
  const old = S.scenes[sceneEdit];
  ask(
    `<h2>Scene ${letters[sceneEdit]}</h2><p>Choose what changes at the next bar.</p>${names.map((n, i) => `<label class="row"><span style="color:${tones[i]}">${n}</span><select id="scene${i}">${choose(['Stop', 'Continue', ...letters], old[i] + 2)}</select></label>`).join('')}<button class="lit" id="setscene">Save scene</button>`
  );
  $('setscene').onclick = () => {
    send('scene', sceneEdit, ...names.map((_, i) => +$('scene' + i).value - 2));
    $('modal').close();
    draw();
  };
}
function options() {
  const m = S.mix[track],
    p = pattern(),
    a = S.arp;
  ask(`<h2>${slotName()} · Track</h2>
 <div class="settings">${numeric('Transpose', 'trans', m[0], -48, 48)}${numeric('Level %', 'level', m[1], 1, 200)}${numeric('Swing %', 'swingtr', m[2], 0, 95)}${numeric('Echoes', 'repeats', m[7], 0, 8)}${numeric('Delay steps', 'delay', m[8] / STEP, 0.01, 64)}${labels('Play', 'looping', ['One shot', 'Loop'], p[1])}</div>
 <h3>Arpeggiator</h3><div class="settings">${numeric('Gate %', 'arpgate', a[1], 1, 400)}${numeric('Octaves', 'arpoct', a[2], 1, 4)}${labels('Keys', 'latch', ['Hold', 'Latch'], a[4])}${labels('Recording port', 'route', ['Live input', 'Arp output'], recordRoute)}</div>
 <div class="cluster"><button id="apply" class="lit">Apply</button><button id="remix">Remix</button><button id="wipe">Clear</button><button id="offtrack">Stop track</button><button id="restart">Launch</button></div>
 <p>The recording port hears your live keys by default. Choose Arp output to print the generated rhythm.</p>`);
  $('apply').onclick = () => {
    send(
      'mix',
      track,
      +$('trans').value,
      +$('level').value,
      +$('swingtr').value,
      ...m.slice(3, 7),
      +$('repeats').value,
      Math.round(+$('delay').value * STEP)
    );
    send('length', track, slot, p[0], +$('looping').value);
    send('arp', a[0], +$('arpgate').value, +$('arpoct').value, a[3], +$('latch').value);
    recordRoute = +$('route').value;
    send('route', recordRoute);
    $('modal').close();
    draw();
  };
  $('remix').onclick = () => {
    $('modal').close();
    $('vary').click();
  };
  $('wipe').onclick = () => {
    $('modal').close();
    $('clear').click();
  };
  $('offtrack').onclick = () => {
    request(2);
    $('modal').close();
    draw();
  };
  $('restart').onclick = () => {
    request(0, track, slot, S.time[3] ? 1 : 0);
    $('modal').close();
    draw();
  };
}
function pickSlot(purpose) {
  const s = Array.from(letters, (_, i) => i).find(
    (i) => !current(track, i).length && !pattern(track, i)[5] && (i !== S.heads[track][0] || !S.time[3])
  );
  if (s == null) return toast('This track has no empty slots');
  if (purpose === 'copy') {
    let r = send('copy', track, slot, track, s);
    if (!r[0]) {
      select(track, s);
      toast('Editing ' + slotName() + ' · launch to hear it');
    }
  }
  if (purpose === 'silent') {
    let r = send('capture', track, s, 0);
    if (!r[0]) {
      select(track, s);
      toast('Captured silently into ' + slotName());
    }
  }
  if (purpose === 'free') {
    if (S.time[3]) send('stop');
    const r = send('free', track, s);
    if (!r[0]) {
      select(track, s);
      toast('Play freely · close loop to repeat');
    }
  }
}
function doClick(e) {
  const b = e.target.closest('button');
  if (!b || !S) return;
  const data = b.dataset;
  if (data.tab != null) {
    mode = +data.tab;
    draw();
    return;
  }
  if (data.tr != null) {
    let i = +data.tr;
    select(i, S.heads[i][0], true);
    return;
  }
  if (data.m) {
    let [i, k] = data.m.split(',').map(Number);
    changeMix(k, !S.mix[i][k], i);
    draw();
    return;
  }
  if (data.cell) {
    if (e.detail && e.target.closest('[data-cell]') === lastLong) {
      lastLong = null;
      return;
    }
    const [i, n, k] = data.cell.split(',').map(Number);
    toggle(i, n, k, e.shiftKey);
    return;
  }
  if (data.hear) {
    enable();
    audition(+data.hear, track);
    return;
  }
  if (data.page) {
    page += +data.page;
    draw();
    return;
  }
  if (data.seek != null) {
    send('seek', +data.seek);
    draw();
    return;
  }
  if (data.scene != null) {
    sceneEdit = +data.scene;
    if (e.shiftKey) {
      editScene();
      return;
    }
    request(1, 0, sceneEdit, S.time[3] ? 1 : 0);
    follow = true;
    if (!S.time[3]) slot = S.heads[track][0];
    draw();
    return;
  }
  if (data.slot) {
    let [i, j] = data.slot.split(',').map(Number);
    if (chainMode) {
      if (i === track && chainList.length < 8) {
        chainList.push(j);
        draw();
      } else toast('Use up to eight slots on ' + names[track]);
      return;
    }
    if (!e.shiftKey) {
      request(0, i, j, S.time[3] ? 1 : 0);
      select(i, j, true);
    } else select(i, j);
    return;
  }
  if (data.new) {
    pickSlot(data.new);
    return;
  }
  if (data.pass) {
    const item = S.passes.find((p) => p[0] === +data.pass);
    send('pass', item[0], 1 - item[4]);
    draw();
    return;
  }
  if (data.row) {
    rowId = +data.row;
    stepAt = Math.floor(selectedRow()[3] / STEP);
    draw();
    return;
  }
  if (data.cancel) {
    send('cancel', +data.cancel);
    draw();
    return;
  }
  if (data.form != null) {
    setCurve(
      Array.from({ length: 16 }, (_, i) =>
        +data.form === 0 ? i * 8 : +data.form === 1 ? Math.round(65 + 59 * Math.sin((i * Math.PI) / 8)) : 0
      ),
      { 5: 1 }
    );
    draw();
    return;
  }
  if (data.raw) {
    $('raw5').value = { on: 144, off: 128, cc: 176 }[data.raw] + track;
    $('raw4').value = 0;
    $('raw7').value = data.raw === 'off' ? 0 : 100;
    if (data.raw === 'cc') $('raw6').value = 74;
    return;
  }
  switch (b.id) {
    case 'sequence':
      if (chainMode) {
        send('chain', track, ...chainList);
        slot = S.heads[track][0];
        follow = true;
        chainList = [];
      }
      chainMode = !chainMode;
      break;
    case 'configure':
      editScene();
      return;
    case 'envelope':
      setCurve(pattern().slice(7), { 5: 1 - pattern()[5] });
      break;
    case 'linear':
      setCurve(pattern().slice(7), { 6: 1 - pattern()[6] });
      break;
    case 'trackopt':
      options();
      return;
    case 'addmsg': {
      let r = updateRaw();
      r[0] = 0;
      writeRow(r);
      break;
    }
    case 'savemsg':
      writeRow(updateRaw());
      break;
    case 'erase':
      send('erase', rowId);
      rowId = 0;
      break;
    case 'count':
    case 'match':
      send('beats', track, slot, +$('beats').value, +(b.id === 'match'));
      break;
    case 'sync':
      request(7, track, slot, S.time[3] ? 1 : 0);
      break;
    case 'one':
      send('one');
      break;
    case 'full':
      looperFull = !looperFull;
      break;
    case 'cue':
      request(9, track, slot, S.time[3] ? 1 : 0, 0, 176 + track, 1, 127, 0);
      break;
    case 'jump':
      send('seek', Math.max(0, +$('seek').value - 1));
      break;
    case 'stall': {
      if (ctx) anchor = ctx.currentTime - (S.time[0] + 5760) / Hz;
      send('advance', 5760);
      lateWindow =
        '120 ms gap · ' +
        S.out.length +
        ' due' +
        (S.out.length ? ' · oldest ' + (S.time[0] - S.out[0][0]) + ' frames late' : '');
      if (ctx) anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
      break;
    }
    case 'pulses': {
      const delta = Math.round((Hz * 60) / 24 / cap(+$('extbpm').value, 20, 300));
      for (let k = 0; k < 24; k++) {
        action('in 4 0 248 0 0 0', 0);
        action('advance ' + delta, 0);
      }
      if (ctx) anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
      refresh();
      return;
    }
    case 'ccsend':
      control(74, Math.floor(Math.random() * 128));
      break;
    case 'trace':
      download('events.json', JSON.stringify(feed));
      return;
    default:
      return;
  }
  draw();
}
let lastLong,
  longTimer,
  drag,
  drawing = false;
document.addEventListener('click', doClick);
document.addEventListener('pointerdown', (e) => {
  let target = e.target.closest('[data-cell]');
  if (target) {
    const [i, n, k] = target.dataset.cell.split(',').map(Number);
    const hits = gridEvents(i, i === track ? slot : S.heads[i][0], n, k);
    drag = hits.length ? { id: e.pointerId, row: hits[0], target } : null;
    lastLong = null;
    longTimer = setTimeout(() => {
      drag = null;
      lastLong = target;
      const [tr, n, k] = target.dataset.cell.split(',').map(Number);
      toggle(tr, n, k, true);
    }, 480);
  }
  if (e.target.closest('.slider')) {
    drawing = true;
    drawPoint(e);
  }
});
document.addEventListener('pointermove', (e) => {
  if (drawing) drawPoint(e);
  if (drag?.id === e.pointerId && e.target.closest('[data-cell]') !== drag.target) clearTimeout(longTimer);
});
function drawPoint(e) {
  const point = document.elementFromPoint(e.clientX, e.clientY)?.closest('[data-point]');
  if (!point) return;
  let rect = point.getBoundingClientRect();
  const v = cap(Math.round((127 * (rect.bottom - e.clientY)) / rect.height), 0, 127);
  let a = pattern().slice(7);
  a[+point.dataset.point] = v;
  setCurve(a, { 5: 1 });
  point.querySelector('b').style.height = (v / 127) * 100 + '%';
  point.querySelector('span').textContent = v;
  point.setAttribute('aria-valuenow', v);
}
function field(e) {
  const el = e.target,
    i = el.id;
  if (el.type === 'range') el.nextElementSibling && (el.nextElementSibling.textContent = el.value);
  if (['vel', 'gate', 'reps', 'chance', 'every', 'offset'].includes(i)) {
    let r = [...(selectedRow() || defaultRow())],
      v = +el.value;
    if (i === 'gate') {
      r[4] = Math.round((STEP * v) / 100);
      if (!r[4]) r[10] = 1;
    }
    if (i === 'offset') r[3] = Math.floor(r[3] / STEP) * STEP + Math.round((STEP * v) / 100);
    if (i === 'vel') r[7] = v;
    if (i === 'reps') {
      r[10] = v;
      if (v > 1 && !r[4]) r[4] = STEP;
    }
    if (i === 'chance') r[9] = v;
    if (i === 'every') r[11] = v;
    writeRow(r);
    workspace();
    paint();
    return;
  }
  if (e.type === 'input') return;
  switch (i) {
    case 'move':
      moveHit(selectedRow(), +el.value - 1);
      return;
    case 'direction':
      changeMix(4, +el.value);
      break;
    case 'speed':
      changeMix(3, +el.value - 1);
      break;
    case 'length':
      send('length', track, slot, Math.round(+el.value * STEP), pattern()[1]);
      break;
    case 'cc':
    case 'channel':
      setCurve(pattern().slice(7), { 3: +$('cc').value, 4: +$('channel').value - 1 });
      break;
    case 'tempo':
      send('tempo', Math.round(+el.value * 1000));
      el.value = S.time[2] / 1000;
      break;
    case 'swing':
      for (let i = 0; i < 8; i++) changeMix(2, cap(+el.value, 0, 95), i);
      break;
    case 'order':
    case 'interval':
      send('arp', +$('interval').value, S.arp[1], S.arp[2], $('order').selectedIndex, S.arp[4]);
      break;
    default:
      return;
  }
  draw();
}
document.addEventListener('change', field);
document.addEventListener('click', (e) => {
  const demos = document.querySelector('.night-links[open]');
  if (demos && !demos.contains(e.target)) demos.open = false;
});
document.addEventListener('keydown', (e) => {
  if (e.key === 'Enter' && e.target.type === 'number') e.target.blur();
});
document.addEventListener('input', (e) => {
  if (e.target.type === 'range' && e.target.id !== 'volume') field(e);
});

function volume() {
  if (audio)
    audio.master.gain.setTargetAtTime(+$('volume').value / 100, ctx.currentTime, 0.008);
}
$('volume').oninput = volume;
function keyDown(n, vel = 104, tr = track, ch = tr, source = 1) {
  if (heldKeys.has(n) || !S) return;
  enable();
  flush();
  const direct = arpOn ? 1 : 3;
  heldKeys.set(n, { tr, ch, direct, source });
  if (recordRoute === 0) action(`in 0 ${tr} ${144 + ch} ${n} ${vel} ${source}`);
  action(`in ${direct} ${tr} ${144 + ch} ${n} ${vel} ${source}`);
  paint();
}
function keyUp(n) {
  let held = heldKeys.get(n);
  if (!held) return;
  const { tr, ch, direct, source } = held;
  heldKeys.delete(n);
  flush();
  if (recordRoute === 0) send('in', 0, tr, 128 + ch, n, 0, source);
  send('in', direct, tr, 128 + ch, n, 0, source);
  if (S.time[6] >= 0) viewDirty = true;
  paint();
}
function control(cc, value, ch = track, source = 1) {
  enable();
  flush();
  if (recordRoute === 0) send('in', 0, track, 176 + ch, cc, value, source);
  send('in', 3, track, 176 + ch, cc, value, source);
}
const fingers = new Map(),
  typing = new Map();
$('keyboard').onpointerdown = (e) => {
  const b = e.target.closest('.key');
  if (!b) return;
  e.preventDefault();
  $('keyboard').setPointerCapture(e.pointerId);
  fingers.set(e.pointerId, +b.dataset.key);
  keyDown(+b.dataset.key);
};
$('keyboard').onpointermove = (e) => {
  const held = fingers.get(e.pointerId);
  if (held == null) return;
  const b = document.elementFromPoint(e.clientX, e.clientY)?.closest('.key');
  if (b && held !== +b.dataset.key) {
    keyUp(held);
    fingers.set(e.pointerId, +b.dataset.key);
    keyDown(+b.dataset.key);
  }
};
for (let ev of ['pointerup', 'pointercancel'])
  document.addEventListener(ev, (e) => {
    clearTimeout(longTimer);
    if (drag?.id === e.pointerId) {
      const b = document.elementFromPoint(e.clientX, e.clientY)?.closest('[data-cell]');
      if (ev === 'pointerup' && b && b !== drag.target) {
        const [tr, n, k] = b.dataset.cell.split(',').map(Number);
        if (tr === drag.row[1]) moveHit(drag.row, n, k);
      }
      drag = null;
    }
    if (drawing) {
      drawing = false;
      draw();
    }
    if (fingers.has(e.pointerId)) {
      keyUp(fingers.get(e.pointerId));
      fingers.delete(e.pointerId);
    }
  });
window.addEventListener('keydown', (e) => {
  if (e.target.closest('header') && e.key === ' ') return;
  const demos = document.querySelector('.night-links[open]');
  if (demos && e.key === 'Escape') {
    demos.open = false;
    demos.querySelector('summary').focus();
    return;
  }
  if (!S || e.repeat || e.ctrlKey || e.altKey || e.metaKey || $('modal').open) return;
  if (e.target.matches('input:not([type=range]),select,textarea')) return;
  const k = e.key.toLowerCase(),
    i = keys.indexOf(k);
  if (e.target.dataset.point != null && k.startsWith('arrow')) {
    const idx = +e.target.dataset.point;
    const values = pattern().slice(7);
    values[idx] = cap(values[idx] + (k === 'arrowup' ? 1 : -1), 0, 127);
    setCurve(values, { 5: 1 });
    draw();
    document.querySelector('[data-point="' + idx + '"]').focus();
    e.preventDefault();
    return;
  }
  if (mode < 2 && ['arrowleft', 'arrowright'].includes(k) && !e.target.matches('input') && selectedRow()) {
    e.preventDefault();
    moveHit(selectedRow(), Math.floor(selectedRow()[3] / STEP) + (k === 'arrowright' ? 1 : -1));
    return;
  }
  if (k === ' ') {
    e.preventDefault();
    run();
  } else if (k === 'escape') stop();
  else if (k === 'r') $('dub').click();
  else if (k === 'c') $('capture').click();
  else if (k === 'z') $('octdn').click();
  else if (k === 'x') $('octup').click();
  else if (i >= 0) {
    let n = (oct + 1) * 12 + i;
    typing.set(e.code, n);
    keyDown(n);
  }
});
window.addEventListener('keyup', (e) => {
  if (typing.has(e.code)) {
    keyUp(typing.get(e.code));
    typing.delete(e.code);
  }
});
window.addEventListener('blur', () => {
  for (const n of [...heldKeys.keys()]) keyUp(n);
  typing.clear();
  fingers.clear();
});
window.addEventListener('resize', () => {
  let n = innerWidth <= 660 ? 8 : 16;
  if (columns !== n && S) {
    columns = n;
    draw();
  }
});
$('play').onclick = run;
$('stop').onclick = stop;
$('step').onclick = () => {
  enable();
  flush();
  send('step');
  if (ctx) anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
  draw();
};
$('panic').onclick = () => {
  send('panic');
  audio?.kill();
  heldKeys.clear();
  draw();
};
$('arp').onclick = () => {
  for (let n of [...heldKeys.keys()]) keyUp(n);
  arpOn = !arpOn;
  if (!arpOn && S.arp[4]) send('arp', ...S.arp.slice(0, 4), 0);
  draw();
};
$('dub').onclick = () => {
  enable();
  flush();
  if (S.time[6] >= 0) {
    send('end');
    toast('Take closed');
  } else {
    if (!S.time[3]) send('play');
    if (!S.heads[track][1] || S.heads[track][0] !== slot) request(0);
    if (!send('dub', track)[0]) toast('Recording ' + slotName() + ' · play a reply');
  }
  draw();
};
$('capture').onclick = () => {
  enable();
  flush();
  let r = send('capture', track, slot);
  if (r[0] < 2) toast(r[0] === 1 ? 'Captured · queued for next bar' : 'Captured into ' + slotName());
  draw();
};
$('undo').title = 'Undo latest overdub on selected pattern';
$('undo').onclick = () => {
  const r = send('undo', track, slot);
  if (!r[0]) toast('Removed one overdub');
  draw();
};
$('free').onclick = () => {
  enable();
  flush();
  if (S.time[7]) {
    if (send('close')[0] === 0) {
      slot = S.heads[track][0];
      follow = true;
      toast('Loop is playing · set the beat count below');
    }
    draw();
  } else if (S.time[3])
    confirmAction(
      'Start a free loop?',
      'The transport will stop. Play a first take in an empty slot and press Close loop to repeat it immediately.',
      () => pickSlot('free')
    );
  else pickSlot('free');
};
$('octup').onclick = () => {
  oct = cap(oct + 1, -1, 7);
  draw();
};
$('octdn').onclick = () => {
  oct = cap(oct - 1, -1, 7);
  draw();
};
let taps = [];
$('tap').title = 'Tap tempo';
$('tap').onclick = () => {
  let now = performance.now();
  if (now - taps.at(-1) > 2000) taps = [];
  taps.push(now);
  taps = taps.slice(-5);
  if (taps.length > 1) {
    let ms = (now - taps[0]) / (taps.length - 1);
    send('tempo', cap(Math.round(60000 / ms), 20, 300) * 1000);
    draw();
  }
};
$('clear').onclick = () =>
  confirmAction(
    'Clear ' + slotName() + '?',
    'Remove all notes, messages and recorded passes from this pattern.',
    () => {
      send('clear', track, slot);
      rowId = 0;
      draw();
    }
  );
$('vary').onclick = () => {
  const next = () => {
    send('vary', track, slot, Math.floor(Math.random() * 2000000));
    rowId = current()[0]?.[0] || 0;
    draw();
    if (S.result[0] === 0) toast('New ' + names[track] + ' pattern');
  };
  if (current().some((r) => r[12]))
    confirmAction(
      'Replace recorded passes?',
      'Remix generates a fresh pattern. Duplicate this one first if you want to keep those passes.',
      next
    );
  else next();
};
let loaded = 1;
$('song').onchange = () => {
  const song = +$('song').value;
  $('song').value = loaded;
  const go = () => {
    const playing = S.time[3];
    stop();
    loaded = song;
    load(loaded);
    if (playing) run();
  };
  if (sessionChanged)
    confirmAction('Switch sessions?', 'Save any changes you want to keep before switching.', go);
  else go();
};
function download(name, data) {
  const el = document.createElement('a'),
    url = URL.createObjectURL(data instanceof Blob ? data : new Blob([data], { type: 'application/json' }));
  el.href = url;
  el.download = name;
  el.click();
  setTimeout(() => URL.revokeObjectURL(url), 2000);
}
$('save').onclick = () => {
  download(
    'miniMIDI-session.json',
    JSON.stringify({ version: 1, score, track, slot, oct, arpOn, recordRoute }, null, 1)
  );
  sessionChanged = false;
  toast('Session and its performance saved');
};
$('open').onclick = () => $('file').click();
async function replay(commands) {
  const engine = await createSequencer();
  for (const line of commands) call(engine, line, -1);
  return engine;
}
$('file').onchange = async (e) => {
  const file = e.target.files[0];
  if (!file) return;
  e.target.value = '';
  try {
    if (file.size > 3000000) throw Error();
    const obj = JSON.parse(await file.text());
    if (
      obj.version !== 1 ||
      !Array.isArray(obj.score) ||
      obj.score.length > 60000 ||
      !/^load [0-5] \d+$/.test(obj.score[0])
    )
      throw Error();
    let total = 0;
    for (let line of obj.score) {
      if (typeof line !== 'string' || line.length > 440 || !/^[a-z]+( -?\d{1,10})*$/.test(line))
        throw Error();
      if (line.startsWith('advance ')) total += Math.max(0, +line.split(' ')[1]);
    }
    if (total > Hz * 7200) throw Error();
    const fresh = await replay(obj.score);
    stop();
    audio?.kill();
    core = fresh;
    score = obj.score;
    feed = [];
    looperAck = lateWindow = '';
    loaded = +score[0].split(' ')[1];
    $('song').value = loaded;
    track = cap(obj.track | 0, 0, 7);
    slot = cap(obj.slot | 0, 0, 7);
    oct = cap(obj.oct | 0, -1, 7);
    arpOn = !!obj.arpOn;
    recordRoute = obj.recordRoute === 1 ? 1 : 0;
    follow = false;
    page = mode = rowId = 0;
    action('state');
    follow = S.heads[track][0] === slot;
    chainMode = false;
    chainList = [];
    sceneEdit = 0;
    if (S.time[3]) action('pause');
    if (ctx) anchor = ctx.currentTime + 0.015 - S.time[0] / Hz;
    sessionChanged = false;
    draw();
    toast('Restored · press Play to continue');
  } catch {
    toast('Could not read this session');
  }
};
async function renderAudio(count = 4) {
  let engine = await replay([...score]);
  let read = (line) => JSON.parse(call(engine, line, 0));
  let st = read('panic');
  let bpm = st.time[2],
    frames = Math.ceil((BAR * count * 1000) / bpm);
  const offline = new OfflineAudioContext(2, frames + Hz, Hz),
    synth = new Monitor(offline);
  synth.master.gain.value = +$('volume').value / 100;
  const add = (res) => {
    for (let e of res.out) synth.send(e, (e[0] - st.time[0]) / Hz);
  };
  read('play');
  while (frames > 0) {
    let n = Math.min(frames, Hz);
    add(read('advance ' + n));
    frames -= n;
  }
  add(read('stop'));
  add(read('advance ' + Hz));
  let result = await offline.startRendering();
  synth.kill();
  return waveBlob(result);
}
$('bounce').onclick = async () => {
  $('bounce').disabled = true;
  toast('Rendering four bars from beat one…');
  try {
    download('miniMIDI-four-bars.wav', await renderAudio());
  } finally {
    $('bounce').disabled = false;
  }
};

$('help').onclick = () =>
  ask(`<h2>Play After Hours</h2>
<p>Choose <strong>Enable sound</strong> to listen. <strong>Space</strong> starts or pauses. <strong>Esc</strong> stops. Try the drum fill on scene C, then bring the whole band back with scene B.</p>
<dl>
<dt>Make a beat</dt><dd>Tap pads to add or remove notes. Hold or Shift-click to select. Drag a hit along its row, edit Step, or use ← and → to move it. Try a gate over 100% for a tie, Hits for a roll or Every 3 for a variation. Click step numbers to seek.</dd>
<dt>Catch an idea</dt><dd>Choose a track. Play A W S E D F T G H J U K like piano keys. Z and X change octave. After two full bars press C. Capture layers onto a playing pattern, or queues a fresh phrase in an empty slot.</dd>
<dt>Loop a reply</dt><dd>R toggles overdub. Add a part each time around. Mute a pass below the keys or undo the entire take. Try Free loop without a clock.</dd>
<dt>Perform</dt><dd>Hold a chord with Arp enabled. Track… controls its speed options, echoes and the recording source. Open Scenes for chains and variations. Inspector shows what the engine handed off.</dd>
<dt>Keep the performance</dt><dd>Save and Open replay your command history. WAV renders four bars of the current selection from the start. Panic clears voices and tails.</dd>
${location.protocol.startsWith('http') ? '<dt>Night Train</dt><dd><a href="night-train.html" target="_blank" rel="noopener">Play the 16-bar Fixed16 show</a> · <a href="night-train.html" download>Download for offline play</a></dd>' : ''}
<dt>Play offline</dt><dd>${location.protocol.startsWith('http') ? '<a download href="miniMIDI-sequencer.html">Download this workbench</a> and open the HTML file in a browser.' : 'This copy works offline.'}</dd>
</dl>`);
function wire() {
  const port = inputDevice?.inputs.get($('min').value);
  if (midiInput) midiInput.onmidimessage = null;
  midiInput = port;
  midiOutput = inputDevice?.outputs.get($('mout').value);
  externalClock = $('external').checked;
  midiThrough = $('bank').checked;
  if (port)
    port.onmidimessage = ({ data }) => {
      let [st, a = 0, b = 0] = data,
        ch = st & 15;
      if (st >= 240) {
        if (externalClock && [248, 250, 251, 252, 242].includes(st)) {
          flush();
          action('in 4 0 ' + st + ' ' + a + ' ' + b + ' 0', 0);
          if (st !== 248) viewDirty = true;
        }
        return;
      }
      flush();
      const tr = midiThrough ? ch % 8 : track;
      if (recordRoute === 0) send('in', 0, tr, st, a, b, 2);
      send('in', arpOn && [128, 144].includes(st & 240) ? 1 : 3, tr, st, a, b, 2);
      if (S.time[6] >= 0) viewDirty = true;
    };
  $('modal').close();
  $('midi').classList.toggle('lit', !!(port || midiOutput));
}
$('midi').onclick = async () => {
  enable();
  try {
    inputDevice = await navigator.requestMIDIAccess({ sysex: false });
  } catch {
    ask(
      '<h2>MIDI ports</h2><p>Use a browser with Web MIDI on localhost or HTTPS and allow MIDI access. The on-screen keys and computer keyboard work offline.</p>'
    );
    return;
  }
  ask(`<h2>MIDI ports</h2>
 <label class="labelled"><span>Input</span><select id="min"></select></label>
 <label class="labelled"><span>Output</span><select id="mout"></select></label>
 <label class="row">Use channels 1–8 as tracks<input type="checkbox" id="bank" ${midiThrough ? 'checked' : ''}></label>
 <label class="row">Follow MIDI clock and transport<input type="checkbox" id="external" ${externalClock ? 'checked' : ''}></label>
 <p>To listen to a Pico, stop browser playback, select its input and enable channels as tracks. Leave output off to avoid feedback.</p>
 <button class="lit" id="wire">Apply</button>`);
  for (let [el, set, selected] of [
    [$('min'), inputDevice.inputs, midiInput],
    [$('mout'), inputDevice.outputs, midiOutput],
  ]) {
    el.add(new Option('Off', ''));
    for (let p of set.values()) el.add(new Option(p.name, p.id, false, p === selected));
  }
  $('wire').onclick = wire;
};
createSequencer()
  .then((mod) => {
    core = mod;
    load(1);
    meter();
    setInterval(flush, 9);
    requestAnimationFrame(ui);
  })
  .catch((err) => {
    $('status').textContent = 'Engine could not start';
    console.error(err);
  });
