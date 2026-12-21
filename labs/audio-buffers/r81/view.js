function groupedReplay(data, captures) {
  const part = name => document.getElementById('group-' + name);
  const number = part('frame'), select = part('run'), options = part('choices');
  const label = {N: 'No B vote', V: 'B absent'};
  const board = ['A', 'B', 'C'];
  const keys = Object.keys(data.trials);
  function show() {
    const key = select.value, row = data.trials[key], i = Number(number.value);
    const frame = row.frames[i], gap = row.gap, stats = data.totals[gap];
    const counts = board.map(b => frame.filter(d => d[2] === b && d[1] === 16).length);
    const total = counts.reduce((x, y) => x + y, 0);
    part('count').textContent = total + ' mono channels';
    part('time').textContent = gap + ' bits · ' + (gap * 1000 / 12.288).toFixed(1) + ' ns per gap';
    part('position').textContent = 'Frame ' + (i + 5);
    number.setAttribute('aria-valuetext', part('position').textContent);
    const strip = part('bits'), cells = part('samples');
    strip.replaceChildren();
    cells.replaceChildren();
    const descriptions = [];
    function add(start, end, written, kind, text) {
      if (end <= start) return;
      const seg = document.createElement('span');
      seg.dataset.who = written;
      seg.dataset.kind = kind;
      seg.style.gridColumn = (start + 1) + ' / span ' + (end - start);
      seg.textContent = text;
      seg.title = 'Bits ' + start + '–' + (end - 1) + ' · ' + (written === '-' ? 'released' : written + ' ' + kind);
      descriptions.push(seg.title);
      strip.appendChild(seg);
    }
    let previous = 0;
    for (const [pos, width, who, ...values] of frame) {
      add(previous, pos, '-', 'gap', '');
      const kind = width === 32 ? 'sync' : width === 16 ? 'PCM16' : 'test';
      add(pos, pos + width, who, kind, width === 32 ? 'Sync' : width === 16 ? who : '');
      const tr = document.createElement('tr');
      for (const s of [pos, who + (kind === 'PCM16' ? '' : ' ' + kind), ...values.map(v => v.toString(16).padStart(width / 4, '0'))]) {
        const td = document.createElement('td');
        td.textContent = s;
        tr.appendChild(td);
      }
      cells.appendChild(tr);
      previous = pos + width;
    }
    add(previous, 256, '-', 'gap', '');
    strip.setAttribute('aria-label', descriptions.join(', '));
    const tail = frame.find(d => d[1] < 16);
    const order = Array.from(new Set(frame.map(d => d[2])));
    const split = order.map(b => b + ' × ' + counts[board.indexOf(b)]).join(' → ');
    let story = split + '. The last ' + gap + ' bits are free for the return to A.';
    if (tail) story += ' The striped end of ' + tail[2] + ' carries ' + tail[1] + ' test bits.';
    if (key[1] === 'N') story = 'All three saw votes from A and C only. A sent the number. All audio slots stayed idle.';
    if (key[1] === 'V') story = 'B voted and then stayed silent. Both peers detected the missing data. Nobody took B’s positions.';
    if (key === 'GP0253') story += ' B returned after a fresh grant.';
    part('detail').textContent = story;
    const handoffs = Object.values(stats.hops).reduce((a,b) => a + b, 0);
    part('retained').textContent = key[1] === 'P'
      ? 'Across the full runs, all three inputs still read the old bit throughout ' + stats.held + ' of ' + handoffs + ' gaps. The next writer began with the opposite bit ' + stats.opposite + ' times. Each first bit arrived correctly.'
      : 'Only driven fields appear here. Unclaimed positions can read back the previous level.';
    part('facts').textContent = key[1] === 'P'
      ? 'Full runs · ' + stats.frames + ' frames · ' + handoffs + ' handoffs · ' + stats.rx + ' matching PCM16 reads'
      : 'Votes ' + board.filter((_, n) => row.votes[0] & (1 << n)).join(' ') + ' · ' + (row.grant.every(Boolean) ? 'Committed' : 'No grant');
  }
  sound.preview(part('detail'), 'burst', 'The selected frame and the next two wrap through the session. Sync plays low. Missing channels leave rests.', () => {
    const frames = data.trials[select.value].frames;
    const notes = [0, 1, 2].flatMap(i => {
      const frame = frames[(Number(number.value) + i) % frames.length];
      const fields = frame.filter(([,width]) => width >= 16).map(([pos,width,b]) => [pos,width,b,width === 32]);
      return frameNotes(fields, i, 1);
    });
    return sound.notes(notes);
  });
  function choose(gap) {
    for (const btn of options.children) btn.setAttribute('aria-pressed', Number(btn.value) === gap);
    select.replaceChildren();
    for (const key of keys.filter(k => data.trials[k].gap === gap)) {
      const title = label[key[1]] || (key === 'GP0253' ? 'Rejoin' : 'Full turn');
      select.add(new Option('Session ' + Number(key.slice(2)) + ' · ' + title, key));
    }
    show();
  }
  for (const gap of [32,16,8,4]) {
    const btn = document.createElement('button');
    btn.value = gap;
    btn.textContent = gap + ' bits';
    btn.onclick = () => choose(gap);
    options.appendChild(btn);
  }
  for (const [name, step] of [['prev',-1],['next',1]]) part(name).onclick = () => {
    number.value = (Number(number.value) + 12 + step) % 12;
    show();
  };
  select.onchange = show;
  number.oninput = show;
  choose(8);
  function save(blob, suffix) {
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = 'miniMIDI-R81-' + suffix;
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1500);
  }
  part('raw').onclick = () => save(new Blob([Uint8Array.from(atob(captures), c => c.charCodeAt(0))]), 'captures.tar.xz');
  part('json').onclick = () => save(new Blob([JSON.stringify(data,null,2)], {type:'application/json'}), 'replay.json');
}
