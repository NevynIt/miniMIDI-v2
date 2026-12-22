import { bank } from './lib/bank.js'
import { slots, inputs, buses, effects, available, stripName } from './model.js'
import { panel, wave, colors } from './art.js'

export const titles = {home:'Rig',apc:'APC Key 25',sequencer:'Sequencer',patchbay:'Patchbay',mixer:'Mixer',synth:'Player'}
const repeat = (n, fn) => Array.from({length:n}, (_,i) => fn(i)).join('')
const color = (rig, i) => i >= 5 ? ['#ffcc7c','#81bef2','#f1f5f9'][i-5] :
  colors[rig.players[i]?.kind] ?? '#818a98'
const hue = (r,i) => `style="--hue:${color(r,i)}"`
const edit = p => `synth.html?id=${p.id}`
const blank = 'target="_blank" rel="noopener"'
const meter = i => `<span class="meterbar" aria-hidden="true"><i data-meter="${i}"></i></span>`
const stereo = `<div class="stereo">${meter(7)}${meter(8)}</div>`
const transport = `<div class="runbox">
  <a href="sequencer.html" ${blank} id="openScore">Open sequencer ↗</a>
  <button data-transport="play" hidden>▶ Play</button>
  <button data-transport="stop" hidden>■ Stop</button>
  </div>`

function heading(title, small, extra = transport) {
  return `<div class="heading"><div><h1>${title}</h1><p>${small}</p></div>${extra}</div>`
}

function launchers() {
  const modules = [['apc',0],['sequencer',2],['patchbay',1],['mixer',3]]
  return `<div class="launchers">${modules.map(([role,c]) => `<a href="${role}.html" ${blank} style="--hue:${colors[c]}">
    <div class="frontcase">${panel(role)}</div>
    <div class="linkname"><i data-online="${role}"></i>${titles[role]}<span>↗</span></div>
  </a>`).join('')}</div>`
}
function library(rig) {
  const full = rig.players.every(Boolean)
  const tiles = bank.map((p,i) => {
    const content = `${wave(i)}<div><strong>${p.name}</strong><small>${p.family}</small></div><b>+</b>`
    return full ? `<div class="preset" style="--hue:${colors[i]}">${content}</div>` :
      `<a class="preset" style="--hue:${colors[i]}" aria-label="Add ${p.name}" href="synth.html?new=${p.key}" ${blank}>${content}</a>`
  }).join('')
  return `<section class="box library" id="library"><div class="caption"><h2>Add a player</h2><small>${bank.length} sounds</small></div>
    <p>${full ? 'Rack full. Remove a player or change its sound.' : 'Each sound opens in a new tab.'}</p>
    <div class="presets">${tiles}</div></section>`
}
function rack(rig) {
  const count = rig.players.filter(Boolean).length
  const rows = rig.players.map((p,i) => {
    const badge = `<span class="number">${slots[i]}</span>`
    if (!p) return `<div class="rackrow empty">${badge}<a href="#library">+ Add a player</a></div>`
    const title = stripName(rig,i)
    return `<div class="rackrow" ${hue(rig,i)}>${badge}
      <a class="playername" ${blank} href="${edit(p)}">${title} <span>↗</span><small data-sources="${i}"></small></a>
      ${meter(i)}
      <button class="try" data-preview="${i}" aria-label="Preview ${title} ${slots[i]}" title="Play a short note">▶</button>
      <button class="remove" data-remove="${i}" aria-label="Remove ${title} ${slots[i]}" title="Remove player">×</button></div>`
  }).join('')
  return `<section class="box rack"><div class="caption"><h2>Live rack</h2><small>${count} / 5 players</small></div>
    ${rows}<div class="masterrow"><a href="mixer.html" ${blank}>Stereo master ↗</a>${stereo}${slider('master','Master',7)}</div>
  </section>`
}
function patchViews() {
  return document.body.hasAttribute('data-patch-views')
    ? `<a class="patchViewsLink" href="r89/" ${blank} title="Open a separate patch">Patch views ↗</a>` : ''
}
function home(rig, playerPage = false) {
  const room=!playerPage && document.body.hasAttribute('data-midi-room')
    ? `<a class="stageLink" href="r116/" ${blank}>APC Live ↗</a><a class="crossingLink" href="r164/" ${blank}>Crossing ↗</a><a class="joinLink" href="r145/" ${blank}>Join the band ↗</a><a class="replayLink" href="r108/" ${blank}>Eight-bar replay ↗</a><a class="roomLink" href="r11/" ${blank}>MIDI room ↗</a><a class="stackLink" href="r21/" ${blank}>Stack rehearsal ↗</a><a class="rehearsalLink" href="r48/" ${blank}>Frame rehearsal ↗</a>` : ''
  return heading(playerPage ? 'DSP players' : 'Virtual Rig',
    playerPage ? 'Open a player to edit its sound, inputs and sends.' : 'Open each instrument or workbench in its own tab.',
    room ? `<div class="runbox">${room}${patchViews()}${transport}</div>` : transport) +
    (playerPage ? '' : launchers()) +
    `<div class="columns"><div>${rack(rig)}
    <div class="footnote"><small id="tabcount"></small><a ${blank} href="three/">Original three-tab demo ↗</a></div></div>
    ${library(rig)}</div>`
}
function inputButton(rig,i,k,cell=false) {
  const name = `${inputs[k]} to ${slots[i]} ${stripName(rig,i)}`
  return `<button data-input="${k}" data-row="${i}" ${hue(rig,i)} aria-pressed="false" aria-label="${name}" title="${name}">${cell === true ? '<i></i>' : cell === 'apc' ? slots[i]+' '+stripName(rig,i) : inputs[k]}</button>`
}
function busButton(rig, i, j, cell=false) {
  if (!(available(i) & (1<<j))) return '<span class="invalid">—</span>'
  const name = `${slots[i]} ${stripName(rig,i)} to ${buses[j]}`
  return `<button data-mix="routes" data-row="${i}" data-bus="${j}" aria-label="${name}" title="${name}" aria-pressed="false" ${hue(rig,i)}>${cell?'<i></i>':'LRXY'[j]}</button>`
}
const sends = (rig,i) => `<div class="sends">${repeat(4,j => busButton(rig,i,j))}</div>`
function slider(key,label,i,cc) {
  return `<label class="slide ${key}"><span>${label} <output></output></span>
    <input type="range" min="0" max="127" data-row="${i}" data-mix="${key}" ${cc === undefined ? '' : 'data-cc="'+cc+'"'} aria-label="${slots[i]} ${label}"></label>`
}

function patchbay(rig) {
  const destinations = rig.players.flatMap((p,i) => p ? [i] : [])
  const sources = [...destinations,5,6]
  return heading('Patchbay', 'Click a crosspoint to connect or disconnect a cable.',
    '<div class="runbox"><button id="diagram">Wiring</button>'+patchViews()+transport+'</div>') +
    `<div class="matrices">
    <section class="box"><div class="caption"><h2>MIDI</h2><small>Sources → players</small></div>
      <div class="scroll"><table class="matrix"><thead><tr><th>Note source</th>
      ${destinations.map(i=>`<th ${hue(rig,i)}><a href="${edit(rig.players[i])}" ${blank}>${slots[i]}<br>${stripName(rig,i)}</a></th>`).join('')}</tr></thead>
      <tbody>${inputs.map((name,k) => `<tr><th>${k>=2?'<small>T'+(k-1)+'</small> ':''}${name}</th>
      ${destinations.map(i=>`<td>${inputButton(rig,i,k,true)}</td>`).join('')}</tr>`).join('')}</tbody></table></div>
      <button data-capture aria-pressed="false">APC keys → Sequencer record</button>
    </section>
    <div><section class="box"><div class="caption"><h2>Audio</h2><small>Sources → buses</small></div>
      <div class="scroll"><table class="matrix"><thead><tr><th>Audio source</th>${buses.map(s=>`<th>${s}</th>`).join('')}</tr></thead>
      <tbody>${sources.map(i=>`<tr ${hue(rig,i)}><th><small>${slots[i]}</small> ${stripName(rig,i)}${meter(i)}</th>
      ${buses.map((_,j)=>`<td>${busButton(rig,i,j,true)}</td>`).join('')}</tr>`).join('')}</tbody></table></div>
      <div class="businfo"><a href="mixer.html" ${blank}>Adjust returns ↗</a>${stereo}</div></section>
      <section class="box trace"><div class="caption"><h2>MIDI trace</h2><button id="freeze">Pause</button></div>
      <div id="trace">Waiting for notes</div></section></div></div>`
}

function mix(rig) {
  const strip = i => {
    const p = rig.players[i]
    if (i < 5 && !p) return `<a class="strip empty" ${blank} href="synth.html"><span class="number">${slots[i]}</span>+ Player</a>`
    const title = stripName(rig,i)
    const fx = i===7 ? 'Stereo out' : i<5 ?
      `<a ${blank} href="${edit(p)}">Edit sound ↗</a>` :
      `<select data-mix="fx" data-row="${i}" aria-label="${slots[i]} effect">${effects.map((name,k)=>`<option value="${k}">${name}</option>`).join('')}</select>`
    return `<div class="strip" ${hue(rig,i)}><span class="number">${slots[i]}</span><h3>${title}</h3>
      <div class="effect">${fx}</div>
      <div class="panrow">${i<7 ? slider('pan','Pan',i) : 'L / R'}</div>
      <div class="fader">${i<7 ? meter(i) : stereo}${slider(i===7?'master':'level','Level',i)}</div>
      ${i<7 ? `<div class="cut">${['mute','solo'].map(key=>`<button data-mix="${key}" data-row="${i}" aria-pressed="false" aria-label="${slots[i]} ${key}">${key}</button>`).join('')}</div>${sends(rig,i)}` :
        '<button data-zero>Silence</button><button data-unity>Unity</button>'}
    </div>`
  }
  return heading('Performance mixer','Five inputs, two effects returns and a stereo master.') +
    `<div class="console">${repeat(8,strip)}</div>
    <div class="footnote">100 = unity gain · X and Y are post-fader sends.<a href="patchbay.html" ${blank}>Patch audio ↗</a></div>`
}

function controller(rig) {
  return heading('APC Key 25','Focus the keyboard and play Z S X D C V or Q 2 W 3 E R.') +
  `<div class="surfaces" aria-label="APC modes">${['Play','Patchbay','Steps','Lanes','Patterns','Mixer','Sends'].map(name=>
    `<button data-mode="${name}" aria-pressed="${name==='Play'}">${name}</button>`).join('')}</div>
  <div id="surfaceInfo" hidden><strong></strong><span></span></div>
  <div class="apc-options"><label>Pad print <select id="pad-print"><option value="">None</option><option value="coords">A1–H5</option><option value="keys">ABC 123</option></select></label><label><input id="labels" type="checkbox"> Extra labels</label></div>
  <div class="board"><apc-key-25 id="apc" aria-label="Play APC Key 25"></apc-key-25></div>
  <div class="controllerinfo">
    <div class="box"><div class="caption"><h2>Keys</h2><output id="apcNote"></output></div><div class="toggles">${rig.players.map((p,i)=> p ? inputButton(rig,i,0,'apc') : '').join('')}</div>
    <button data-capture aria-pressed="false">APC keys → Sequencer record</button></div>
    <div class="box"><div class="caption"><h2>Pads</h2><a href="patchbay.html" ${blank}>Patch ↗</a></div>
      <p>Kick, clap, hats and rim repeat across each row. The top row follows the eight tracks. The five scene buttons launch A–E.</p></div>
    <div class="box"><div class="caption"><h2>Encoders</h2><a href="mixer.html" ${blank}>Mix ↗</a></div>
      <p>K1–5 set player levels. K6–7 set returns and K8 controls the master. Track buttons 1–7 toggle mute.</p></div>
  </div>`
}

function keyboard(kit) {
  if (kit) return `<div class="drums">${[36,38,42,50].map((n,i)=>`<button data-key="${n}">${inputs[i+2]}</button>`).join('')}</div>`
  const keys = 'awsedftgyhujkolp;'
  let pos = 0
  return `<div class="ivories">${repeat(25,k => {
    const black = [1,3,6,8,10].includes(k%12)
    const left = pos - (black ? .31 : 0)
    if (!black) pos++
    return `<button data-key="${60+k}" aria-label="MIDI note ${60+k}" class="${black?'black':'white'}" style="left:${left/15*100}%">${keys[k]?.toUpperCase() ?? ''}</button>`
  })}</div>`
}
function player(rig, i) {
  const p = rig.players[i], program = bank[p.kind]
  return `<div ${hue(rig,i)}>${heading(program.name,program.description,`<a class="add" href="synth.html" ${blank}>+ New player</a>`)}
    <div class="editorcols">
      <section class="box instrument">
        <div class="caption"><h2>Player ${slots[i]}</h2><select aria-label="Program" id="program">${bank.map(({name},k)=>`<option value="${k}" ${k===p.kind?'selected':''}>${name}</option>`).join('')}</select></div>
        <div class="display">${wave(p.kind)}<div><small>${program.key==='kit'?'Night Train':'DSP-VM · Fixed16'}</small><h2>${program.family}</h2></div></div>
        <div class="knobs">${program.knobs.map(([cc,name])=>slider('knob',name,i,cc)).join('')}</div>
        ${keyboard(program.key==='kit')}
      </section>
      <div><section class="box"><div class="caption"><h2>MIDI input</h2><a href="patchbay.html" ${blank}>Patch ↗</a></div>
        <div class="toggles">${inputs.map((_,k)=>inputButton(rig,i,k)).join('')}</div></section>
        <section class="box"><div class="caption"><h2>Audio output</h2><a ${blank} href="mixer.html">Mix ↗</a></div>
        ${meter(i)}${slider('level','Level',i)}${slider('pan','Pan',i)}${sends(rig,i)}</section>
        <button class="danger" data-remove="${i}">Remove player</button>
      </div>
    </div></div>`
}

export function view(page, rig, id) {
  if (page === 'home') return home(rig)
  if (page === 'patchbay') return patchbay(rig)
  if (page === 'apc') return controller(rig)
  if (page === 'mixer') return mix(rig)
  const i = rig.players.findIndex(p => p && p.id === id)
  return i === -1 ? home(rig,true) : player(rig,i)
}
