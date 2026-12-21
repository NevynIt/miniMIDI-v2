function updateReplay(records, control) {
  const root = document.querySelector('#r42');
  const get = selector => root.querySelector(selector);
  const links = ['R42', 'R73', 'R41'];
  const total = d => (d.sendMs[0] + d.sendMs[1]) / 1000;
  const seconds = ms => (ms / 1000).toFixed(3) + ' s';
  const occupied = i => records.R42.staging.nonblankInclusive.some(([a,b]) => a <= i && i <= b);
  const captions = {
    R42: 'The 213 sectors that held data took a median 70.65 ms per command. Blank sectors took 29.50 ms. Compare sectors 197 and 198 to see the change.',
    R73: 'Direct UART ran at 115,200 baud. The host sent the bytes straight to B and checked C separately. The same image and staging window were used.',
    R41: 'A sent each sector to B on the 100 kHz management bus. A waited 90 ms before requesting a receipt. The host reconnected at the checkpoint.'
  };
  let key = 'R42';
  const slider = get('#up-sector');
  function select() {
    const i = Number(slider.value), d = records[key];
    get('#up-cursor').style.left = (i + 0.5) * 100 / 356 + '%';
    const elapsed = d.sectorMs[i].toFixed(2);
    const text = 'Sector ' + i + ' · ' + (occupied(i) ? 'held data' : 'was blank') + ' · ' + elapsed + ' ms';
    get('#up-inspect').textContent = text;
    slider.setAttribute('aria-valuetext',text);
    get('#up-jumps').querySelectorAll('button').forEach(button =>
      button.setAttribute('aria-pressed', Number(button.dataset.i) === i));
  }
  function draw(name) {
    key = name;
    const d = records[name], sec = total(d);
    const ceiling = Math.ceil(Math.max(...d.sectorMs) / 20) * 20;
    get('#up-total').textContent = sec.toFixed(3) + ' s';
    get('#up-rate').textContent = (d.bytes / 1024 / sec).toFixed(2) + ' KiB/s · ' + d.witness + ' C status replies';
    get('#up-y').textContent = '0 – ' + ceiling + ' ms';
    get('#up-caption').textContent = captions[key];
    const svg = get('#up-timeline');
    svg.replaceChildren();
    for (const used of [true,false]) {
      const path = document.createElementNS(svg.namespaceURI,'path');
      path.setAttribute('d', d.sectorMs.map((ms,i) => occupied(i) === used ?
        'M' + (i*3+1.5) + ' 180V' + (180-180*ms/ceiling).toFixed(2) : '').join(''));
      path.setAttribute('stroke',used ? '#ffb785' : '#cafa81');
      path.setAttribute('stroke-width','2.3');
      svg.appendChild(path);
    }
    get('#up-links').querySelectorAll('button').forEach(button =>
      button.setAttribute('aria-pressed', button.dataset.link === name));
    select();
  }
  slider.oninput = select;
  for (const button of get('#up-links').children) button.onclick = () => draw(button.dataset.link);
  for (const button of get('#up-jumps').children) button.onclick = () => {
    slider.value = button.dataset.i;
    select();
  };
  sound.preview(get('#up-caption'), 'sectors', 'Eight sectors near the cursor. Longer commands stretch the beat, blank sectors play low and the selected sector gets an accent.', () => {
    const i = Number(slider.value);
    const start = Math.max(0, Math.min(i - 3, 348));
    let at = 0;
    return sound.notes(records[key].sectorMs.slice(start, start + 8).map((ms,j) => {
      const duration = .065 + ms / 1300;
      const note = [at, (occupied(start+j) ? 62 : 50) + [0,7,3,7][j%4], duration, start+j === i ? .28 : .13];
      at += duration;
      return note;
    }));
  });
  draw(key);
  for (const [label, value] of [
    ['Transfer',d => total(d).toFixed(3) + ' s'],
    ['Reset to v1',d => d.bootMs[0].toFixed(2) + ' ms'],
    ['Prefix check',d => seconds(d.resumeMs)],
    ['Verify image',d => seconds(d.hashMs[0])],
    ['Rollback',d => seconds(d.bootMs[1])],
    ['Confirm',d => seconds(d.bootMs[2])],
    ['Reboot',d => seconds(d.bootMs[3])]
  ]) {
    const row = get('#up-compare tbody').insertRow();
    const title = document.createElement('th');
    title.scope = 'row';
    title.textContent = label;
    row.appendChild(title);
    links.forEach(k => row.insertCell().textContent = value(records[k]));
  }
  const faults = [
    ['Missing frame',1,'A omitted frame 3. Both receivers counted 21 of 22 frames. B accepted the repeated page.'],
    ['Duplicate',2,'A sent frame 2 twice, replacing frame 3. The length was right. The frame numbers exposed the error.'],
    ['Bad CRC',3,'A flipped one payload bit. Both boards rejected the checksum before B could write the page.'],
    ['Clock cut',4,'A stopped the clocks 160 bits into frame 4. Both boards saw 29 words. A restarted at the beginning of the page.'],
    ['Lost receipt',5,'A ignored the last receipt. B compared the repeated final page to flash and confirmed the same verified image.'],
    ['Retry limit',6,'A ignored three replies in a row. B wrote once, recognized both repeats and later timed out to the original voice.']
  ];
  let attempts;
  sound.preview(get('#up-story'), 'retries', 'Each attempt starts with a low note. Word count sets its length. B’s reply sets the next pitch and the measured time sets the pace.', () => {
    let at = 0;
    const replies = {MISSING:50, FRAME:53, CRC:55, CUT:48, VERIFIED:69, 'VERIFIED DUP':72, ACK:62, DUP:65};
    return sound.notes(attempts.flatMap(r => {
      const duration = r.words / 800;
      const notes = [[at, 38, duration], [at + duration, replies[r.b], .2]];
      at += .43 + r.totalUs/10000;
      return notes;
    }));
  });
  function replay(n) {
    const [,fault,story] = faults[n];
    const first = control.findIndex(r => r.fault === fault && (fault !== 5 || r.command === 'BLf'));
    attempts = control.slice(first,first + (fault === 6 ? 3 : 2));
    const list = get('#up-attempts');
    list.replaceChildren();
    for (const values of [
      ['Try','Words','B · GP5','C · GP6','Time'],
      ...attempts.map(r => [r.attempt,r.words,r.b,r.c,(r.totalUs/1000).toFixed(2) + ' ms'])
    ]) {
      const line = document.createElement('div');
      for (const v of values) {
        const cell = document.createElement('span');
        cell.textContent = v;
        line.appendChild(cell);
      }
      list.appendChild(line);
    }
    get('#up-story').textContent = story;
    [...get('#up-faults').children].forEach((b,i) => b.setAttribute('aria-pressed',n===i));
  }
  faults.forEach(([label],i) => {
    const b = document.createElement('button');
    b.textContent = label;
    b.onclick = () => replay(i);
    get('#up-faults').appendChild(b);
  });
  replay(0);
  get('#up-download').onclick = () => {
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([JSON.stringify({records,control},null,2)],{type:'application/json'}));
    a.download = 'miniMIDI-R42-timings.json';
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href),1000);
  };
}
