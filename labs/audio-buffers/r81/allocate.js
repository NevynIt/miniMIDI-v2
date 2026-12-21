// Patch edits affect one 256-bit circular frame. A always owns the number.
function framePlan(counts, gap) {
  const turns = counts.map((count, board) => ({count, board})).filter(t => !t.board || t.count);
  const changes = turns.length === 1 ? 0 : turns.length;
  const audio = counts.reduce((x, y) => x + y, 0);
  const capacity = Math.floor((240 - gap * changes) / 16);
  const spare = 240 - 16 * audio - gap * changes;
  const spans = [];
  let pos = 0;
  function add(board, kind, width) {
    if (width) spans.push({board, kind, width, pos});
    pos += width;
  }
  if (spare >= 0) {
    add(0, 'sync', 16);
    for (const t of turns) {
      for (let k = 0; k < t.count; ++k) add(t.board, 'audio', 16);
      if (t === turns.at(-1)) add(null, 'spare', spare);
      if (changes) add(null, 'gap', gap);
    }
  }
  return {turns, changes, capacity, audio, spare, spans};
}

// Maximise the number of participating boards first. A may be sync only.
// Any boards beyond that listen until channels are released.
function balanceFrame(boards, gap) {
  let n = boards, available;
  while (n > 1 && (n - 1) * 16 + n * gap > 240) n--;
  available = Math.floor((240 - (n > 1 ? n * gap : 0)) / 16);
  const counts = Array(boards).fill(0);
  for (let i = 0; i < available; ++i) counts[(i + 1) % n]++;
  return counts;
}

function patchSimulator(data) {
  const ui = name => document.getElementById('slot-' + name);
  const id = board => String.fromCharCode(65 + board);
  const colors = ['#b4a1f9', '#ffb785', '#c3f56a', '#82dbf6', '#ffa9b9', '#ffd776'];
  const color = i => colors[i] || 'hsl(' + (i * 137 % 360) + ' 64% 74%)';
  const boards = ui('boards'), margin = ui('gap'), writers = ui('writers');
  for (let i = 1; i <= 16; ++i) boards.add(new Option(i, i));
  for (let i = 0; i <= 16; ++i) margin.add(new Option(i + (i === 1 ? ' bit' : ' bits'), i));
  let counts;
  let accepted;
  sound.preview(ui('bits'), 'patch', 'One low note marks sync. Each channel on the displayed map plays its writer’s pitch. Listen for rests between groups.', () => {
    const fields = accepted.filter(s => s.board !== null).map(s => [s.pos, s.width, s.board, s.kind === 'sync']);
    return sound.notes([...frameNotes(fields), ...frameNotes(fields, 2)]);
  });
  function render() {
    const gap = Number(margin.value);
    const plan = framePlan(counts, gap);
    const {turns, changes, capacity, audio, spare, spans} = plan;
    for (const [i, control] of [...writers.children].entries()) {
      control.querySelector('output').textContent = counts[i];
      control.querySelector('button').disabled = counts[i] === 0;
      control.lastChild.disabled = counts[i] === 15;
    }
    const over = spare < 0;
    ui('fit').textContent = '';
    ui('status').classList.toggle('over', over);
    ui('capacity').textContent = audio + ' of ' + Math.max(0, capacity) + ' mono channels';
    ui('left').textContent = over ? -spare + ' bits over budget' : spare + ' spare bits';
    if (over) {
      ui('sum').textContent = 'This edit needs ' + (256 - spare) + ' bits. The wire still shows the last map that fit. Reduce a count, shorten the gap or balance the channels.';
      ui('route').textContent = 'Proposed map · ' + changes + ' changes × ' + gap + ' bits';
      return;
    }
    accepted = spans;
    const wire = ui('bits');
    const desc = [];
    wire.replaceChildren();
    for (const {board, kind, pos, width} of spans) {
      const field = document.createElement('span');
      field.style.gridColumn = (pos + 1) + ' / span ' + width;
      field.dataset.kind = kind;
      if (board !== null) {
        field.dataset.board = id(board);
        field.style.backgroundColor = kind === 'sync' ? '#e5dfff' : color(board);
        field.textContent = kind === 'sync' ? '#' : id(board);
      }
      field.title = 'Bits ' + pos + '–' + (pos + width - 1) + ' · ' + (board === null ? '' : id(board) + ' ') + kind;
      desc.push(field.title);
      wire.appendChild(field);
    }
    wire.setAttribute('aria-label', desc.join(', '));
    ui('sum').textContent = '16 sync bits (#) + ' + (16 * audio) + ' audio bits + ' + changes + ' × ' + gap + ' gap bits + ' + spare + ' spare = 256 bits.';
    ui('route').textContent = changes
      ? turns.map(t => id(t.board)).join(' → ') + ' → A · ' + changes + ' changes · ' + (gap * 1000 / 12.288).toFixed(1) + ' ns of blank clocks each'
      : 'A only · no writer changes across the frame boundary';
    const match = Object.entries(data.runs).find(([key, r]) => key.startsWith('G') &&
      r.sync === 16 && r.gap === gap && counts.join() === r.counts.join() && r.order.includes('ABC'));
    if (match) {
      ui('fit').textContent = 'Shared run ' + match[0] + ' used this split' + (spare ? ' and drove the spare bits as a test pattern.' : '.');
    } else if (changes && 16 + 16 * counts[0] + gap < 48) {
      ui('fit').textContent = 'Budget only. The first follower would start before bit 48, the earliest position in this PIO test.';
    } else {
      ui('fit').textContent = 'Budget only. This exact map was outside the three-board trial.';
    }
  }
  function edit(next) {
    counts = next;
    writers.replaceChildren();
    counts.forEach((value, i) => {
      const row = document.createElement('div'), label = document.createElement('strong');
      label.textContent = id(i);
      label.style.backgroundColor = color(i);
      const output = document.createElement('output');
      output.setAttribute('aria-label', id(i) + ' mono channels');
      function step(delta, text) {
        const button = document.createElement('button');
        button.type = 'button';
        button.setAttribute('aria-label', (delta > 0 ? 'Add channel to ' : 'Remove channel from ') + id(i));
        button.textContent = text;
        button.onclick = () => { counts[i] += delta; render(); };
        return button;
      }
      row.append(label, step(-1, '−'), output, step(1, '+'));
      writers.appendChild(row);
    });
    render();
  }
  const reset = () => { boards.value = 3; margin.value = 4; edit([6, 4, 4]); };
  boards.onchange = ui('fill').onclick = () => edit(balanceFrame(Number(boards.value), Number(margin.value)));
  margin.onchange = render;
  ui('reset').onclick = reset;
  reset();
}

function sustainedResults(data, archives) {
  patchSimulator(data);
  const ui = name => document.getElementById('slot-' + name);
  const runs = Object.entries(data.runs).filter(([id]) => id[0] === 'G');
  ui('interruption').textContent = 'An earlier 2/6/6 run stopped at frame ' +
    data.interruption.A.frame.toLocaleString('en-US') +
    '. All three readers missed C’s first data. The 16-bit table below uses the retest firmware, which checks sync one tick later to match the receiver. The interrupted run is available separately.';
  const number = n => n.toLocaleString('en-US');
  const sum = values => values.reduce((x, y) => x + y, 0);
  function addRow(name, columns) {
    const row = ui(name).insertRow();
    for (const value of columns) row.insertCell().textContent = value;
    return row;
  }
  const select = ui('run');
  function inspect() {
    const run = data.runs[select.value];
    const records = Object.entries(run.boards).map(([b, v]) => b + ' ' + number(v.checked) + ' checked');
    ui('receivers').textContent = records.join(' · ') + ' · ' + run.wraps + ' counter wraps · peak backlog ' +
      Math.max(...Object.values(run.boards).map(v => v.backlog)) + ' frame';
    if (run.source === 'aligned') {
      ui('receivers').textContent += ' · Early sync mismatches B ' + number(run.boards.B.early) + ', C ' + number(run.boards.C.early);
    }
  }
  function show(width) {
    for (const b of ui('select').children) b.setAttribute('aria-pressed', Number(b.value) === width);
    const list = runs.filter(([id, r]) => r.sync === width);
    ui('tested').replaceChildren();
    select.replaceChildren();
    for (const gap of new Set(list.map(([id, r]) => r.gap))) {
      const trials = list.filter(([id, r]) => r.gap === gap);
      const n = sum(trials[0][1].counts);
      const frames = sum(trials.map(([id, r]) => r.frames));
      const errors = sum(trials.flatMap(([id, r]) => Object.values(r.boards).map(v => v.errors)));
      addRow('tested', [gap + (gap === 1 ? ' bit' : ' bits'), n, trials.length, number(frames), errors]);
      for (const [id, r] of trials) {
        select.add(new Option(id + ' · ' + gap + (gap === 1 ? ' bit' : ' bits') + ' · ' + r.order.join('/') + ' · ' + r.counts.join('/'), id));
      }
    }
    ui('notes').textContent = width === 16
      ? 'With four blank bits the boards split 14 channels as 6/4/4 or 2/6/6. The last writer also drove four test bits. With zero, each board sent five channels. The order stayed fixed within each run.'
      : 'A used an extra 16 bits for the number. B and C exchanged positions every frame, testing all six directions in a single run.';
    ui('phase').hidden = width !== 16;
    const suspect = list.find(([id, r]) => Object.values(r.boards).some(v => v.early));
    select.value = (suspect || list.at(-1))[0];
    inspect();
  }
  for (const b of ui('select').children) b.onclick = () => show(Number(b.value));
  const focus = data.runs.GP1189;
  ui('phase-info').textContent = 'In GP1189, one of the four zero-gap runs, two passive readers sampled sync a tick earlier. Out of ' +
    number(focus.frames) + ' words, they recorded the following misses. Frame indices start at zero.';
  const hex = v => v.toString(16).padStart(4, '0').toUpperCase();
  for (const board of ['B', 'C']) {
    const v = focus.boards[board];
    addRow('misses', [board, number(v.early), number(v.at), hex(v.old), hex(v.expect)]);
  }
  sound.preview(ui('receivers'), 'run', 'Two frames of the selected run, stretched into beats. Hear the channel split and whether B and C trade places.', () => {
    const run = data.runs[select.value], notes = [];
    for (let i = 0; i < 2; i++) {
      const order = run.order[i % run.order.length];
      const fields = [[0, run.sync, 'A', true]];
      let pos = run.sync;
      for (const board of order) {
        for (let j = 0; j < run.counts['ABC'.indexOf(board)]; j++) {
          fields.push([pos, 16, board]);
          pos += 16;
        }
        pos += run.gap;
      }
      notes.push(...frameNotes(fields, i * 1.5, 1.5));
    }
    return sound.notes(notes);
  });
  select.onchange = inspect;
  show(16);
  let pulseNotes;
  sound.preview(ui('pulses'), 'pulses', 'Two pitches follow the selected writers. Each measured tick lasts 30 ms here. The second pair repeats an octave higher.', () => sound.notes(pulseNotes));
  function pulsePair(t, j, selected) {
    for (const button of ui('timing').querySelectorAll('button')) button.setAttribute('aria-pressed', button === selected);
    const [direction, pos, ticks] = t.handoffs[j];
    const [on, off, next, end] = t.pulses[j];
    const beat = (end - on) * .03 + .22;
    pulseNotes = [0, 1].flatMap(i => [
      [i * beat, voice(direction[0]) + i*12, (off - on)*.03],
      [i * beat + (next - on)*.03, voice(direction[1]) + i*12, (end - next)*.03]
    ]);
    const interval = (ticks * 1000 / 120).toFixed(1);
    const plot = ui('pulses');
    plot.replaceChildren();
    // All choices use the same scale. Only the two measured enable
    // pulses and the interval between them are shown.
    for (const [label, left, right] of [[direction[0], on, off], [ticks, off, next], [direction[1], next, end]]) {
      const field = document.createElement('span');
      field.style.gridColumn = (left - on + 1) + ' / span ' + (right - left);
      field.dataset.symbol = label;
      field.textContent = label;
      plot.appendChild(field);
    }
    plot.setAttribute('aria-label', direction[0] + ' on ' + (off-on) + ' ticks, both markers low for ' + ticks + ' ticks, ' + direction[1] + ' on ' + (end-next) + ' ticks');
    ui('probe').textContent = direction[0] + ' → ' + direction[1] + ' · ' + ticks + ' ticks between pulses (' + interval + ' ns) · ' +
      t.gap + (t.gap === 1 ? ' blank bit' : ' blank bits') + ' · read by ' + t.observer + ' · ' +
      t.source + '/' + t.case + ' · frame ' + (Math.floor(pos/256)+1) + ', bit ' + (pos%256);
  }
  let tightest;
  for (const gap of [2, 1, 0]) {
    const captures = data.timing.filter(t => t.gap === gap);
    const row = addRow('timing', [gap]);
    for (const direction of ['AB', 'AC', 'BA', 'BC', 'CA', 'CB']) {
      let best;
      for (const t of captures) {
        t.handoffs.forEach(([d, pos, ticks], j) => {
          if (d === direction && (!best || ticks < best.ticks)) best = {t, j, ticks};
        });
      }
      const button = document.createElement('button');
      button.textContent = best.ticks;
      button.setAttribute('aria-label', gap + ' blank bits, ' + direction[0] + ' to ' + direction[1] + ', ' + best.ticks + ' ticks');
      button.onclick = () => pulsePair(best.t, best.j, button);
      row.insertCell().appendChild(button);
      if (!tightest || best.ticks < tightest.ticks) tightest = {ticks:best.ticks, button};
    }
  }
  tightest.button.click();
  const n = tightest.ticks;
  ui('minimum').textContent = 'At zero blank bits the shortest observed interval was ' + n + ' ticks (' +
    (n * 1000 / 120).toFixed(1) + ' ns). Allow two ticks for the pair of sampled edges. These copies time the commands. Actual pad turn-off and current on the shared wire remain unmeasured.';
  const files = {
    json: 'Decoded results · JSON', aligned: 'Aligned runs', stream: '32-bit sweep',
    withdrawal: 'Interrupted run', repro: 'Separate retests', pilot: 'Timing pilot',
    trigger: 'Trigger capture', 'pad-rate': 'Pad calibration', 'pad-check': 'Isolated checks'
  };
  for (const [id, label] of Object.entries(files)) ui('archive').add(new Option(label, id));
  ui('download').onclick = () => {
    const id = ui('archive').value;
    const link = document.createElement('a');
    const raw = id === 'json' ? JSON.stringify(data, null, 2) : Uint8Array.from(atob(archives[id]), c => c.charCodeAt(0));
    link.href = URL.createObjectURL(new Blob([raw]));
    link.download = 'miniMIDI-R81-' + (id === 'json' ? 'loads.json' : id + '.tar.xz');
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1500);
  };
}
