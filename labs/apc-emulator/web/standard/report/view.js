const $ = (s) => document.querySelector(s),
  page = $('#page');
$('#back').onclick = () => {
  window.scrollTo(0, 0);
  $('header a').focus({ preventScroll: true });
};
// Only send an ID. The editor owns compilation, undo and the unsaved rack.
const channel = window.BroadcastChannel && globalThis.crypto?.randomUUID
  ? new BroadcastChannel('miniMIDI.rack.v1') : null;
const target = new URLSearchParams(location.search).get('rack');
if(channel) page.addEventListener('click', event => {
  const button = event.target.closest('[data-add-rack]');
  if(!button || button.disabled) return;
  event.preventDefault();
  const request = crypto.randomUUID(), racks = new Map();
  const status = button.closest('.moduleEntry').querySelector('output');
  button.disabled = true;
  const finish = text => {
    channel.removeEventListener('message', receive);
    clearTimeout(timeout);
    button.disabled = false;
    status.textContent = text;
  };
  const send = id => {
    status.textContent = 'Adding…';
    channel.postMessage({action:'add', request, target:id, module:button.dataset.addRack});
  };
  function receive({data}) {
    if(data?.request !== request) return;
    if(data.action === 'rack') racks.set(data.id,data.name);
    if(data.action === 'failed') finish(data.error);
    if(data.action === 'added') {
      finish('Added to '+data.name);
      if(target) window.close();
    }
  }
  channel.addEventListener('message', receive);
  let timeout = setTimeout(()=>finish('No reply. Check the rack tab before retrying.'),4000);
  if(target) return send(target);
  status.textContent = 'Looking for open racks…';
  channel.postMessage({action:'list',request});
  setTimeout(()=>{
    if(!racks.size) return finish('Open a rack in this browser or choose + New rack.');
    if(racks.size===1) return send(racks.keys().next().value);
    finish('');
    status.textContent = 'Choose a rack ';
    for(const [id,name] of racks){
      const choice = document.createElement('button');
      choice.textContent = name+' · '+id.slice(0,4);
      choice.onclick = e=>{
        e.preventDefault();
        button.disabled=true;
        channel.addEventListener('message',receive);
        timeout=setTimeout(()=>finish('No reply. Check the rack tab.'),4000);
        send(id);
      };
      status.append(choice);
    }
  },300);
});
const response = await fetch(new URL('./catalogue.json', import.meta.url)).catch(() => null);
const data = response?.ok ? await response.json().catch(() => null) : null;
const measured = await fetch(new URL('../designer/measurements.json',import.meta.url)).then(r=>r.json()).catch(()=>null);
const [linked,packages]=await Promise.all(['linked','images'].map(name=>fetch(new URL('../designer/'+name+'.json',import.meta.url)).then(r=>r.json()).catch(()=>null)));
if (!data || !measured || !packages || !linked || !data.items.every(t=>measured[t.id]&&linked[t.id])) {
  page.innerHTML =
    '<p role="alert">Could not load the module report. Reload the page or download the workbook below.</p>';
} else {
  start(data);
}
function start(data) {
  const { items, physical, media, status: statuses, cap, crossover, files, headers } = data;

  const measurement=(t,c,table=measured)=>{
    const row=table[t.id], v=row[c];
    if(v.total==null)return {mean:"—",peak:"—",late:"—"};
    return {mean:fmt(v.total/row.blocks),peak:v.peak,late:v.late};
  };
  const editor = './native/';
  const esc = (s) =>
    String(s)
      .replaceAll('&', '&amp;')
      .replaceAll('<', '&lt;')
      .replaceAll('>', '&gt;')
      .replaceAll('"', '&quot;');
  const fmt = (x) => Number(x).toLocaleString('en-US', { maximumFractionDigits: 3 });
  const pair = (n, t) => '<div class="stat"><strong>' + n + '</strong><small>' + t + '</small></div>';
  const tbl = (titles, rows) =>
    '<div class="scroll"><table><thead><tr>' +
    titles.map((v) => '<th>' + esc(v) + '</th>').join('') +
    '</tr></thead><tbody>' +
    rows.map((r) => '<tr>' + r.map((v) => '<td>' + esc(v) + '</td>').join('') + '</tr>').join('') +
    '</tbody></table></div>';
  const info = (title, html) =>
    '<details class="info"><summary>' + title + '</summary>' + html + '</details>';
  const opts = (ls) => ls.map((s) => '<option>' + esc(s) + '</option>').join('');
  const groups = [...new Set(items.map((t) => t.group))];
  const download = (file, obj) => {
    const link = document.createElement('a'),
      raw = typeof obj === 'string' ? obj : JSON.stringify(obj, null, 2);
    link.download = file;
    link.href = URL.createObjectURL(
      new Blob([raw], { type: typeof obj === 'string' ? 'text/plain' : 'application/json' }),
    );
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 3000);
  };
  function panel(t) {
    const b = t.groupBuild,
      x = b.rp2040,
      y = b.rp2350;
    const both = (label, k) => [label, fmt(x[k]), fmt(y[k])];
    const knobs = Object.entries(t.params).map(([k, p]) => [k, p.value, p.min, p.max, p.unit || '—']);
    return (
      '<div class="body"><code>' +
      esc(t.id) +
      '.cpp</code> &nbsp; <small>' +
      esc(t.inventory) +
      '</small><p>' +
      esc(t.detail) +
      (['apc','apcMk2','surface','webSurface'].includes(t.id)?' <a href="usb/">Play the complete APC instrument</a> · <a href="native/?instrument=apc">Edit instrument C++</a>':'') +
      '</p><p><strong>Software pass.</strong> ' +
      esc(t.checks) +
      (measured[t.id].evidence==='emulated'
        ? ' Digital output matched WebAssembly in emulation. Board timings are pending.</p>'
        : ' Digital output matched WebAssembly on both processors.</p>') +
      tbl(
        ['Q15 · 32 frames', 'RP2040', 'RP2350'],
        [
          ['Raw kernel · B', fmt(t.raw.rp2040.bytes), fmt(t.raw.rp2350.bytes)],
          both('Linked MM2 · B', 'bytes'),
          both('Movable group · B', 'mmg'),
          both('Slots · 2 KiB', 'slots'),
          ...(t.updated?[]:[both('Emulated stack · B', 'stack'),
          both('Arm instructions', 'instructions'),
          both('Estimated · µs', 'model')]),
          ['Board mean · µs',measurement(t,'rp2040').mean,measurement(t,'rp2350').mean],
          ['Board peak · µs',measurement(t,'rp2040').peak,measurement(t,'rp2350').peak],
          ['Late blocks / 750',measurement(t,'rp2040').late,measurement(t,'rp2350').late],
          ['Test rack · B',fmt(linked[t.id].rp2040.bytes),fmt(linked[t.id].rp2350.bytes)],
          ['Rack mean · µs',...['rp2040','rp2350'].map(k=>measurement(t,k,linked).mean)],
          ['Rack peak · µs',measurement(t,'rp2040',linked).peak,measurement(t,'rp2350',linked).peak],
          ['Rack late / 750',measurement(t,'rp2040',linked).late,measurement(t,'rp2350',linked).late],
        ],
      ) +
      tbl(
        [t.updated?'Earlier version · R588':'On the host', 'Median µs', 'P95 µs'],
        [
          ['C++17', t.cpu.median, t.cpu.p95],
          ['Chromium WASM', t.browser.median, t.browser.p95],
        ],
      ) +
      '<p class="hint">WASM file ' +
      fmt(b.wasm32.bytes) +
      ' B · ' +
      (t.used.length ? 'Shared constants ' + esc(t.used.join(', ')) : 'No lookup tables') +
      '</p>' +
      '<p><b>Inputs</b> &nbsp; ' +
      esc(t.inputs.join(', ') || '—') +
      '<br><b>Outputs</b> &nbsp; ' +
      esc(t.outputs.join(', ') || '—') +
      '</p>' +
      (knobs.length ? tbl(['Control', 'Default', 'Min', 'Max', 'Unit'], knobs) : '') +
      '<div class="actions"><button class="primary" data-save="' +
      t.id +
      '">Save project</button><button data-code="' +
      t.id +
      '">Save C++</button><a class="button" href="' +
      editor +
      '?module=' +
      encodeURIComponent(t.id) +
      '">Open in editor ↗</a><a class="button" href="./planner.html?plan=build&amp;module=' + encodeURIComponent(t.id) + '">Open in Firmware Designer ↗</a></div>' +
      info('C++ source', '<pre>' + esc(files[t.id]) + '</pre>') +
      (t.used.length ? info('tables.hpp', '<pre>' + esc(headers['tables.hpp']) + '</pre>') : '') +
      '</div>'
    );
  }
  page.addEventListener('click', (e) => {
    const k = e.target.dataset;
    if (k.example) download('crossover.json', crossover);
    if (k.code) download(k.code + '.cpp', files[k.code]);
    if (k.save) {
      const t = items.find((t) => t.id === k.save),
        sources = {
          'module.cpp': files[t.id],
          'bridge.hpp': headers['bridge.hpp'],
          'minimidi.hpp': headers['minimidi.hpp'],
        };
      if (t.used.length) sources['tables.hpp'] = headers['tables.hpp'];
      download(t.id + '.json', {
        name: t.name,
        format: 'q15',
        root: 'rack',
        units: [{ id: 'rack', sources: ['module.cpp'], requires: [] }],
        files: sources,
        commands: t.commands,
        mounts: [],
        moduleId: t.id,
      });
    }
  });
  function modules(params) {
    page.innerHTML =
      '<div class="toolbar"><input id="query" type="search" aria-label="Find a module" placeholder="Name, ID or function"><select id="group" aria-label="Category"><option value="">All categories</option>' +
      opts(groups) +
      '</select><select id="scope" aria-label="Implementation"><option value="">All statuses</option>' +
      opts(Object.keys(statuses)) +
      '</select><select id="view" aria-label="Comparison"><option value="mem">Group size · bytes</option><option value="measured">Board peak · µs</option><option value="linked">Test rack peak · µs</option><option value="est">Pico estimates · µs</option><option value="pc">PC and WASM · median µs</option></select></div>' +
      info(
        'How to read the numbers',
        '<p>Open an entry for its source, controls and results. Board peaks are observations from 750 calls per entry. Estimates use the instruction model. The separate <a href="#pico">Pico tests</a> show measurements on both boards. Save project includes the common headers for the Native modules editor. Save C++ extracts one file.</p><p>Group sizes include the MM2 adapter, placement records and trailer. A module uses whole 2 KiB slots. The test frame occupies 5,960 bytes separately. The raw kernel size excludes the module adapter and packaging.</p><p>Each block has 32 frames at 48 kHz, giving 666.67 µs. The model uses instructions executed in block 8 × 1.5 cycles per instruction ÷ 125 or 150 MHz. Stack depth comes from the same emulated block. Generators hold four keys. No peripheral, contention, clock jitter or interrupt cost is simulated.</p><p>PC and Chromium timings are the median and P95 of 31 batch averages, each with 16,384 calls after warm-up, on one AMD Ryzen AI MAX+ 395. Short peaks can disappear in a batch average.</p>' +
          Object.entries(statuses)
            .map(([k, v]) => '<p><b>' + k + '</b> · ' + esc(v) + '</p>')
            .join(''),
      ) +
      '<div class="results"><span id="matches" aria-live="polite"></span><a id="clear" hidden href="#catalogue">Clear filters</a></div><div id="rows"></div>';
    const render = () => {
      const text = $('#query').value.toLowerCase().trim(),
        g = $('#group').value,
        s = $('#scope').value,
        view = $('#view').value;
      const filtered = items.filter(
        (t) =>
          (!g || g === t.group) &&
          (!s || s === t.status) &&
          [t.name, t.id, t.inventory, t.group, t.detail].join(' ').toLowerCase().includes(text),
      );
      $('#clear').hidden = !(text || s || g || view !== 'mem');
      $('#matches').innerHTML =
        '<span class="count">' +
        filtered.length +
        ' / 120 ENTRIES</span> &nbsp; <small>' +
        (view === 'mem'
          ? 'Movable Q15 packages'
          : view === 'linked' ? 'Module with test routing · observed peak' : view === 'measured' ? 'Observed peak · 750 blocks per board' : view === 'est'
            ? 'Estimates only · defaults at 125 / 150 MHz'
            : 'Measured throughput · one host') +
        '</small>';
      const label = (title, v) => '<span class="num"><small>' + title + ' </small>' + v + '</span>';
      $('#rows').innerHTML =
        groups
          .map((k) => {
            const subset = filtered.filter((t) => t.group === k);
            if (!subset.length) return '';
            return (
              '<div class="headline"><h2>' +
              esc(k) +
              '</h2><span class="count">' +
              subset.length +
              '</span></div><div class="stack">' +
              subset
                .map((t) => {
                  const a = t.groupBuild.rp2040,
                    b = t.groupBuild.rp2350;
                  const metric = (c) => (view === 'mem' ? fmt(c.mmg) + ' B' : measured[t.id].evidence==='emulated'?'Emulated':t.updated?'See board results':c.model.toFixed(1) + ' µs');
                  const nums =
                    ['measured','linked'].includes(view) ? ['rp2040','rp2350'].map(cpu=>label(cpu.toUpperCase(),measurement(t,cpu,view==='linked'?linked:measured).peak==='—'?'Pending':(view==='linked'?linked:measured)[t.id][cpu].peak+' µs')).join('') : view === 'pc'
                      ? t.updated ? label('Earlier version','R588') : label('C++', t.cpu.median.toFixed(3) + ' µs') +
                        label('WASM', t.browser.median.toFixed(3) + ' µs')
                      : label('RP2040', metric(a)) + label('RP2350', metric(b));
                  return (
                    '<div class="moduleEntry"><details class="module" data-id="' +
                    t.id +
                    '"><summary class="entry"><span class="name">' +
                    esc(t.name) +
                    '</span><span class="chip ' +
                    t.status.toLowerCase() +
                    '">' +
                    t.status +
                    '</span>' +
                    nums +
                    '</summary></details><span class="quickLinks"><a href="native/?module='+encodeURIComponent(t.id)+'">C++</a>'+
                    '<a href="planner.html?plan=build&amp;module='+encodeURIComponent(t.id)+'">Designer</a>'+
                    (channel?'<button data-add-rack="'+esc(t.id)+'">+ Add to rack</button>':'')+
                    '<a href="./?studio=empty&amp;add='+encodeURIComponent(t.id)+'">+ New rack</a></span><output role="status"></output></div>'
                  );
                })
                .join('') +
              '</div>'
            );
          })
          .join('') || '<p>No matching module. Try another category or clear the search.</p>';
      document.querySelectorAll('.module').forEach(
        (el) =>
          (el.ontoggle = () => {
            if (el.open && !el.querySelector('.body'))
              el.insertAdjacentHTML('beforeend', panel(items.find((t) => t.id === el.dataset.id)));
          }),
      );
    };

    const filters = ['query', 'group', 'scope', 'view'];
    for (const key of filters) {
      const el = $('#' + key);
      if (
        params.has(key) &&
        (key === 'query' || Array.from(el.options).some((o) => o.value === params.get(key)))
      )
        el.value = params.get(key);
      el.oninput = () => {
        const parts = new URLSearchParams();
        for (const name of filters) {
          const value = $('#' + name).value;
          if (value && !(name === 'view' && value === 'mem')) parts.set(name, value);
        }
        history.replaceState(null, '', '#catalogue' + (parts.size ? '?' + parts : ''));
        render();
      };
    }
    render();
  }
  function packageEvidence(){
    const rows=[];
    for(const [id,name] of [['Tracks','Tracks scene'],['Rhythm','Rhythm scene'],['Compact','Rhythm · 8-bit log'],['Patch','Tracks patch'],['rack','Split keys']]){
      const shot=packages.images[id];
      for(const cpu of ['rp2040','rp2350']){
        const m=shot[cpu];
        rows.push([name,cpu.toUpperCase(),fmt(m.block),fmt(m.group),fmt(m.end),(m.total/m.block).toFixed(1),m.peak,m.late,shot.crc]);
      }
    }
    const {Tracks:a,Rhythm:b}=packages.packing;
    return '<h2>Firmware Designer · installed presets</h2><p>Each image ran on both boards. The processor reads the packaged session and samples from flash. The browser prepares event times. Digital output matched the same project in WebAssembly. A block contains 32 frames at 48 kHz. Late counts start at 667 µs.</p>'+
      tbl(['Preset','Target','Blocks','Group B','Flash end B','Mean µs','Peak µs','Late','Output CRC'],rows)+
      `<p>Pack scan · ${a.under2} of ${a.scenes} Tracks scenes and ${b.under2} of ${b.scenes} Rhythm scenes fit a 2 MiB budget with 128 KiB set aside. All ${a.under4+b.under4} fit 4 MiB by size. With the optional lower-fidelity 8-bit log sample encoding, ${b.compact2} Rhythm scenes fit 2 MiB. The hardware runs above cover individual examples. ${b.ambiguities} ambiguous Rhythm hits used the track default.</p>
      <p>Tracks uses one active sample per drum track. Its synth approximates the patch. This player omits mixer automation, Grid FX and external synth sound. The USB receiver starts silent and renders digitally on request.</p>
      <a class="button" href="planner.html?plan=build">Prepare a firmware image</a>`;
  }
  function boards() {
    page.innerHTML =
      '<h2>All 120 modules · R590</h2><p>Kit and Drums now use the R594 code. Their current measurements are digital replays in emulation. At R590 each Q15 project ran separately in SRAM on a YD-RP2040 and a WeAct RP2350B. Compare the <a href="#catalogue?view=measured">observed peaks</a> or download the <a href="report/boards.csv">timing table</a>. Each total covers 750 calls with the stock test inputs. Physical audio and display drivers remain separate.</p><p>In a second run each module was connected in a small test rack. Compare <a href="#catalogue?view=linked">the 120 racks</a> or download the <a href="report/linked.csv">paired measurements</a>. Routing, controls and endpoint costs are included. TDM endpoints use in-memory loopback.</p>'+packageEvidence()+'<h2>Physical boards · R585</h2><p class="intro">This earlier run covered Gain and Four notes. The complete catalogue follows a separate protocol.</p><p>One invocation processes 32 frames at 48 kHz. Times cover the module call. The test used USB CDC and a RAM receiver. The boards produced matching digital results at both addresses.</p>' +
      ['rp2040', 'rp2350']
        .map(
          (c) =>
            '<h2>' +
            (c === 'rp2040' ? 'YD-RP2040' : 'WeAct RP2350B') +
            '</h2>' +
            tbl(
              ['Project', 'Format', 'Mean µs', 'Peak µs', 'Linked B'],
              physical
                .filter((p) => p.location === 'First' && p.chip === c)
                .map((p) => [p.name, p.format, p.mean.toFixed(2), p.peak, fmt(p.image)]),
            ),
        )
        .join('') +
      '<p>Each row covers 256 Gain calls or 1,500 Four notes calls. Both targets used software floating point. Four notes links a score reader, sequencer and monophonic PCM sampler with two RAM files. A separate firmware build handles streaming.</p>' +
      '<h2>What the receiver used</h2>' +
      tbl(
        ['Board', 'Image B', 'Through BSS', 'Stack B'],
        [
          ['RP2040', '24,412', '35,068', '4,096'],
          ['RP2350', '24,700', '34,892', '4,096'],
        ],
      ) +
      '<p class="hint">Through BSS includes the RAM image and test frame. Budget a 2 KiB heap and the separate 64 KiB group window.</p>' +
      '<h2>Linked example · Piano + Flute</h2><p>In this software check, two instruments feed separate low-pass and high-pass branches. One C++ header supplies the phase, sine and tangent tables. Six table definitions become three. The two versions matched across 72 full calls in each Arm model.</p>' +
      tbl(
        ['Target', 'Private B', 'Shared B', 'Slots'],
        [
          ['RP2040', '5,832', '4,556', '3 → 3'],
          ['RP2350', '5,148', '3,872', '3 → 2'],
          ['WASM', '7,738', '6,458', '—'],
        ],
      ) +
      '<p class="hint">Arm figures include the movable package. WASM figures are file sizes. The linker shares tables within one group. These are software checks.</p><div class="actions"><button class="primary" data-example="yes">Save Piano + Flute project</button><a class="button" href="' +
      editor +
      '">Open editor ↗</a></div>';
  }
  function mediaView() {
    page.innerHTML =
      '<h2>Original files and Pico exports</h2><p>The browser opens complete Packs. <a href="./planner.html?plan=build">Firmware Designer</a> can package one scene with its NCS, event schedule and required PCM, or a synth patch. Chip tests cover selected scenes. The counts below are browser coverage.</p><a class="button" href="' +
      editor +
      '#sampler">Open sampler ↗</a><br><br><div class="gallery">' +
      media
        .map(
          (m) =>
            '<div class="card"><h3>' +
            esc(m[0]) +
            '</h3><p>' +
            esc(m[1]) +
            '</p><p>' +
            esc(m[2]) +
            '</p><small>' +
            esc(m[3]) +
            '</small></div>',
        )
        .join('') +
      '</div>';
  }
  function firmware() {
    page.innerHTML =
      '<h2>90 firmware capabilities</h2><p>The 120 rack entries reference 40 capability IDs. A single ID can describe an entire family of instruments. The inventory also includes storage, system services and authoring tools. A reference records a relationship. It does not certify end-to-end coverage.</p><div class="toolbar"><input type="search" id="lookup" aria-label="Search firmware" placeholder="Capability or module"></div><div id="refs"></div>';
    function view() {
      let g = '',
        q = $('#lookup').value.trim().toLowerCase();
      $('#refs').innerHTML =
        Object.entries(cap)
          .filter(([id, c]) =>
            [id, c.section, c.title, c.modules.join(' '), c.extra].join(' ').toLowerCase().includes(q),
          )
          .map(([id, c]) => {
            let h = g !== c.section ? '<h2>' + esc(c.section) + '</h2>' : '';
            g = c.section;
            return (
              h +
              '<div class="card"><b class="count">' +
              id +
              '</b> &nbsp; <strong>' +
              esc(c.title) +
              '</strong><p>' +
              esc(c.modules.join(' · ') || c.extra || 'No direct rack entry in R588') +
              '</p></div>'
            );
          })
          .join('') || '<p>No matching capability.</p>';
    }
    $('#lookup').oninput = view;
    view();
  }
  function overview() {
    const statusesList = Object.entries(statuses)
      .map(([name, note]) => ({
        name,
        note,
        count: items.filter((t) => t.status === name).length,
      }))
      .sort((a, b) => b.count - a.count);
    const categories = groups.map((name) => ({ name, count: items.filter((t) => t.group === name).length }));
    const jump = (field, name) => '#catalogue?' + new URLSearchParams({ [field]: name });
    page.innerHTML = `
   <form class="find" role="search">
    <input type="search" aria-label="Find a module" placeholder="Module name or ID">
    <button class="primary" type="submit">Search</button>
   </form>
   <div class="metrics">
    ${pair(items.length, 'Software passes')}
    ${pair('120', 'Timed on both chips')}
    ${pair('445', 'Circuit scenes')}
   </div>
   <div class="intro">
     All 120 modules and their 120 connected racks matched WebAssembly on both boards. <a href="designer/miniMIDI-120.zip" download>Get the test kit · 13 MB</a>. Compare <a href="#catalogue?view=measured">physical timings</a> and sizes.
     <a href="#pico">Gain and Four notes</a> were measured separately on both boards.
     <a href="#samples">Circuit Tracks and Rhythm</a> scenes can also be packaged for a Pico.
   </div>
   <div class="columns">
    <section>
      <h2>Browse by category</h2>
      <div class="categories">
       ${categories
         .map(
           ({ name, count }) => `
        <a href="${jump('group', name)}"><span>${esc(name)}</span><b>${count}</b></a>`,
         )
         .join('')}
      </div>
    </section>
    <section>
      <h2>Implementation status</h2>
      <div class="scopes">
      ${statusesList
        .map(
          ({ name, note, count }) => `
       <a href="${jump('scope', name)}">
        <span class="chip ${name.toLowerCase()}">${count} · ${esc(name)}</span>
        <span>${esc(note)}</span>
       </a>`,
        )
        .join('')}
      </div>
    </section>
   </div>`;
    $('.find').onsubmit = (e) => {
      e.preventDefault();
      const q = $('.find input').value.trim();
      location.hash = q ? jump('query', q) : '#catalogue';
    };
  }

  const views = new Map(
    Object.entries({ overview, catalogue: modules, pico: boards, samples: mediaView, firmware }),
  );
  function route() {
    const [section, query] = location.hash.slice(1).split('?');
    const current = views.has(section) ? section : 'overview';
    for (const link of document.querySelectorAll('nav a')) {
      if (link.hash === '#' + current) link.setAttribute('aria-current', 'page');
      else link.removeAttribute('aria-current');
    }
    views.get(current)(new URLSearchParams(query));
  }
  window.addEventListener('hashchange', () => {
    route();
    window.scrollTo(0, 0);
    page.focus({ preventScroll: true });
  });
  route();
}
