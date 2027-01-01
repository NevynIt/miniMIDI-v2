import { performanceRack, starterSong } from './stage-engine.mjs'
export { prepareStage } from './stage-engine.mjs'

const $ = (id) => document.getElementById(id)
const parts = [0, 1, 9]
const names = ['Keys', 'Bass', 'Drums']
const chromatic = 'C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ')
const scales = [
  [0, 2, 4, 5, 7, 9, 11],
  [0, 2, 3, 5, 7, 8, 10],
  [0, 2, 3, 5, 7, 9, 10],
  [0, 2, 4, 5, 7, 9, 10],
]
const kit = [36, 38, 42, 46, 39, 45, 50, 56]
const drums = ['Kick', 'Snare', 'Hat', 'Open', 'Clap', 'Tom', 'Cga', 'Tabla']
const keys = 'awsedftgyhujkolp;'
const preference = 'minimidi.sound'
const pressed = (button, on) => button.setAttribute('aria-pressed', String(on))
function button(text, action) {
  const b = document.createElement('button')
  b.textContent = text
  b.onclick = action
  return b
}
function preferenceValue() {
  try {
    return localStorage.getItem(preference)
  } catch {
    return null
  }
}

export function createStage(selection, catalogue, download, stopTest) {
  const events = new AbortController()
  const listen = (el, name, fn) => el.addEventListener(name, fn, { signal: events.signal })
  const stage = $('stage')
  const monitor = !selection.sounds.length
  const tone = $('tone'),
    groove = $('groove'),
    surface = $('pads'),
    piano = $('piano')
  const noteText = (n) => pitch(n)
  const message = (text) => ($('stageMessage').textContent = text)
  const stock = selection.sounds.map((k) => RackModel.types[k].name).join(' + ')
  const addOptions = (el, list) => el.replaceChildren(...list.map((name, i) => new Option(name, i)))
  tone.replaceChildren()
  if (!monitor) tone.add(new Option('Rack · ' + stock, 'rack'))
  for (const s of catalogue.sounds) tone.add(new Option(s.name, s.key))
  tone.value = monitor ? 'sound.piano' : 'rack'
  $('toneLabel').textContent = monitor ? 'Browser monitor' : 'Instrument'
  const controls = {
    tone,
    volume: $('volume'),
    cutoff: $('cutoff'),
    wet: $('wet'),
    tempo: clamp(selection.tempo, 45, 200),
    arp: selection.midi.includes('arp'),
    fx: !!selection.effects.length,
    midi: {},
  }
  for (const [id, value] of Object.entries({
    volume: 74,
    velocity: 94,
    cutoff: 100,
    wet: 0,
    bpm: controls.tempo,
  }))
    $(id).value = value
  const midiPanel = $('midiControls')
  midiPanel.replaceChildren()
  for (const key of selection.midi) {
    if (key === 'arp') continue
    controls.midi[key] = {}
    for (const [name, spec] of Object.entries(RackModel.types[key].parameters)) {
      const line = document.createElement('label')
      const title = document.createElement('span')
      const input = document.createElement('input')
      Object.assign(input, {
        type: 'range',
        min: spec.min,
        max: spec.max,
        value: spec.value,
        step: spec.step,
      })
      function set() {
        const value = +input.value
        controls.midi[key][name] = value
        title.textContent =
          (key === 'filter' || key === 'scale' ? name : RackModel.types[key].name) + ' · ' + value
      }
      set()
      input.oninput = () => {
        set()
        audio.graph()
      }
      line.append(title, input)
      midiPanel.append(line)
    }
  }
  const audio = performanceRack(selection, controls)
  let songData = lastSong?.song ?? starterSong(controls.tempo)
  if (lastSong && lastSong.tempo !== selection.tempo) songData.tempo = controls.tempo
  controls.tempo = songData.tempo
  $('bpm').value = controls.tempo
  audio.graph()
  const starters = ['A · Daybreak', 'B · Neon', 'C · Offbeat', 'D · Take 1', 'E · Take 2']
  addOptions(groove, starters)
  groove.value = songData.selected[0]
  addOptions($('rootKey'), chromatic)
  $('scaleName').selectedIndex = 0
  let muted = preferenceValue() === 'off',
    hold = false,
    recording = false,
    click = false,
    playing = false
  let head = -1,
    nextBeat,
    clock,
    view = controls.arp ? 'Chords' : 'Notes',
    part = 0,
    octave = 4
  let recentTap = [],
    history = [],
    previewId = 0,
    animation,
    disposed = false
  const active = new Map(),
    sustained = new Set(),
    pointers = new Map(),
    disabled = new Set()
  const stamp = new Map([
    [0, [60]],
    [1, [36]],
    [9, [36]],
  ])
  const partPattern = (p) => songData.patterns[p][songData.selected[p]]
  const period = () => 15000 / controls.tempo
  const velocity = () => +$('velocity').value
  const buttons = (id, list) => $(id).replaceChildren(...list)
  const tickLabel = () => (head === -1 ? '' : String(head + 1).padStart(2, '0') + ' / 32')
  const notice = monitor
    ? 'MIDI-only rack. The browser monitor supplies the sound.'
    : 'The rack plays through the APC browser engine.'
  $('stageInfo').textContent =
    notice +
    ' Loops, backing parts and panel edits stay in the browser. Save song stores the notes and tempo separately from the firmware.'
  if (controls.tempo !== selection.tempo) $('stageInfo').textContent += ' The player uses 45–200 BPM.'
  message('')
  const soundOn = () => !muted && (!!audio.scope() || preferenceValue() === 'on')
  function updateSound() {
    $('sound').textContent = soundOn() ? 'Mute sound' : 'Enable sound'
    pressed($('sound'), soundOn())
    $('instrument').textContent =
      (tone.value === 'rack' ? 'Rack · ' : monitor ? 'Monitor · ' : 'Audition · ') +
      (tone.value === 'rack' ? stock : tone.selectedOptions[0].textContent)
  }
  function wake() {
    stopTest()
    if (muted) return
    try {
      audio.start()
      updateSound()
    } catch {
      muted = true
      updateSound()
      message('Audio unavailable. Enable sound to retry.')
    }
  }
  function mute(value) {
    muted = value
    if (muted) panic()
    updateSound()
  }
  $('sound').onclick = () => {
    const on = !soundOn()
    try {
      localStorage.setItem(preference, on ? 'on' : 'off')
    } catch {}
    mute(!on)
    if (on) {
      message('')
      wake()
    }
  }
  listen(window, 'storage', (e) => {
    if (e.key === preference) mute(e.newValue !== 'on')
  })
  tone.onchange = () => {
    audio.graph()
    updateSound()
    wake()
    preview(0, [60, 64, 67])
  }
  for (const input of [controls.volume, controls.wet, controls.cutoff]) input.oninput = audio.mix
  const arp = $('arpeggiate'),
    fx = $('rackFx')
  arp.onclick = () => {
    controls.arp = !controls.arp
    pressed(arp, controls.arp)
    audio.graph()
  }
  fx.hidden = !selection.effects.length
  fx.textContent = selection.effects.map((key) => RackModel.types[key].name).join(' + ')
  fx.onclick = () => {
    controls.fx = !controls.fx
    pressed(fx, controls.fx)
    audio.graph()
  }
  pressed(arp, controls.arp)
  pressed(fx, controls.fx)
  pressed($('pedal'), false)
  pressed($('clickTrack'), false)
  $('clickTrack').onclick = () => {
    click = !click
    pressed($('clickTrack'), click)
  }
  function setTempo(n) {
    controls.tempo = songData.tempo = clamp(Math.round(n) || 120, 45, 200)
    $('bpm').value = controls.tempo
    if (playing) nextBeat = performance.now() + period()
    audio.graph()
  }
  $('bpm').onchange = (e) => setTempo(Number(e.target.value))
  $('tap').onclick = () => {
    const now = performance.now()
    if (now - recentTap.at(-1) > 1400) recentTap = []
    recentTap = [...recentTap.slice(-4), now]
    if (recentTap.length > 1) setTempo((60000 * (recentTap.length - 1)) / (now - recentTap[0]))
  }
  function release(key) {
    const group = active.get(key)
    if (!group) return
    clearTimeout(group.timer)
    for (const off of group.ends) off()
    active.delete(key)
    sustained.delete(key)
  }
  function play(key, p, hits, duration) {
    release(key)
    const group = {
      p,
      hits,
      start: performance.now(),
      ends: hits.map(({ n, v }) => audio.play(p, n, v)),
    }
    active.set(key, group)
    if (duration) group.timer = setTimeout(() => release(key), duration)
  }
  function preview(p, notes) {
    play(
      'test' + previewId++,
      p,
      notes.map((n) => ({ n, v: velocity() })),
      330,
    )
  }
  function finish(key) {
    const group = active.get(key)
    if (!group || group.p === 9) return
    // A mobile browser can recycle a pointer id before the old chord ends.
    const tail = 'tail' + previewId++
    active.delete(key)
    active.set(tail, group)
    if (hold) {
      sustained.add(tail)
      if (sustained.size > 8) release(sustained.values().next().value)
    } else {
      const remaining = 100 - (performance.now() - group.start)
      if (remaining > 0) group.timer = setTimeout(() => release(tail), remaining)
      else release(tail)
    }
  }
  function remember() {
    history.push(structuredClone(songData))
    if (history.length > 32) history.shift()
    $('undo').disabled = false
  }
  function strike(key, p, notes, v) {
    wake()
    stamp.set(p, notes)
    const hits = notes.map((n) => ({ n, v }))
    play(key, p, hits, p === 9 ? 400 : 0)
    if (recording && playing) {
      const step = (head + (nextBeat - performance.now() < period() / 2 ? 1 : 0)) % 32
      const cell = partPattern(p)[step]
      const merged = new Map([...cell, ...hits].map((hit) => [hit.n, hit]))
      if (merged.size <= 4) {
        remember()
        partPattern(p)[step] = [...merged.values()]
      } else message('Four notes fit in a step. Clear it or choose another step.')
    }
    if (view === 'Steps') drawPads()
  }
  function transport() {
    $('playLoop').textContent = playing ? '■ Stop' : '▶ Play loop'
    pressed($('playLoop'), playing)
    pressed($('overdub'), recording)
  }
  function tick() {
    if (!playing) return
    const now = performance.now()
    if (now >= nextBeat) {
      head = (head + 1) % 32
      for (const p of parts) {
        const hits = partPattern(p)[head]
        if (!disabled.has(p) && hits.length)
          play('loop' + p + ':' + head, p, hits, period() * (p === 9 ? 1.4 : p === 1 ? 2.45 : 1.75))
      }
      if (click && head % 4 === 0) play('click', 9, [{ n: head % 16 === 0 ? 50 : 42, v: 108 }], 75)
      nextBeat += period()
      if (nextBeat < now) nextBeat = now + period()
      showHead()
    }
    clock = setTimeout(tick, Math.max(1, nextBeat - performance.now()))
  }
  function start() {
    wake()
    playing = true
    nextBeat = performance.now()
    tick()
    transport()
  }
  function stop() {
    playing = recording = false
    clearTimeout(clock)
    head = -1
    for (const key of active.keys()) if (key.startsWith('loop') || key === 'click') release(key)
    transport()
    showHead()
  }
  const capture = $('capture')
  const take = $('take')
  let recorder
  capture.hidden = !window.MediaRecorder
  function stopCapture() {
    if (recorder?.state === 'recording') recorder.stop()
    capture.textContent = 'Record audio'
    pressed(capture, false)
  }
  capture.onclick = () => {
    if (recorder?.state === 'recording') {
      stopCapture()
      return
    }
    wake()
    const source = audio.scope()
    if (!source) return
    let stream
    try {
      stream = source.context.createMediaStreamDestination()
      source.connect(stream)
      const writer = new MediaRecorder(stream.stream)
      const chunks = []
      writer.ondataavailable = (e) => {
        if (e.data.size) chunks.push(e.data)
      }
      writer.onstop = () => {
        try {
          source.disconnect(stream)
        } catch {}
        stream.stream.getTracks().forEach((t) => t.stop())
        if (!chunks.length) {
          message('No audio captured. Play a few notes during recording.')
          return
        }
        const type = writer.mimeType || chunks[0].type
        const extension = type.includes('mp4') ? 'm4a' : type.includes('ogg') ? 'ogg' : 'webm'
        const file = new Blob(chunks, { type })
        lastTake = { file, extension }
        if (disposed && stage.hidden) return
        take.hidden = false
      }
      writer.start(1000)
      recorder = writer
      pressed(capture, true)
      capture.textContent = '■ End take'
    } catch {
      if (stream) source.disconnect(stream)
      stream?.stream.getTracks().forEach((t) => t.stop())
      message('Audio capture is unavailable here. Save song still works.')
    }
  }
  take.hidden = !lastTake
  take.onclick = () => download(lastTake.file, 'performance.' + lastTake.extension)
  function panic() {
    stopCapture()
    stop()
    pointers.clear()
    hold = false
    pressed($('pedal'), false)
    for (const key of active.keys()) release(key)
    audio.silence()
    updateSound()
    stopTest()
  }
  $('panic').onclick = panic
  $('pedal').onclick = () => {
    hold = !hold
    pressed($('pedal'), hold)
    if (!hold) for (const key of sustained) release(key)
  }
  $('playLoop').onclick = () => (playing ? stop() : start())
  $('overdub').onclick = () => {
    recording = !recording
    if (recording && !playing) start()
    transport()
  }
  groove.onchange = () => {
    for (const p of parts) songData.selected[p] = +groove.value
    if (playing) {
      const rec = recording
      stop()
      recording = rec
      start()
    }
    drawPads()
  }
  buttons(
    'tracks',
    parts.map((p, i) => {
      const b = button(names[i], () => {
        if (disabled.delete(p)) pressed(b, true)
        else {
          disabled.add(p)
          pressed(b, false)
          for (const [key, g] of active) if (key.startsWith('loop') && g.p === p) release(key)
        }
      })
      pressed(b, true)
      return b
    }),
  )
  $('clearTrack').onclick = () => {
    remember()
    songData.patterns[part][songData.selected[part]] = blankPattern()
    drawPads()
  }
  $('undo').disabled = true
  $('undo').onclick = () => {
    songData = history.pop()
    groove.value = songData.selected[0]
    setTempo(songData.tempo)
    $('undo').disabled = !history.length
    drawPads()
  }
  $('saveSong').onclick = () =>
    download(
      new Blob([JSON.stringify({ version: 2, data: songData })], { type: 'application/json' }),
      'song.json',
    )
  $('loadSong').onclick = () => $('songFile').click()
  $('songFile').onchange = async (e) => {
    const file = e.target.files[0]
    e.target.value = ''
    if (!file) return
    try {
      if (file.size > 500000) throw Error()
      const doc = JSON.parse(await file.text())
      if (disposed) return
      if (doc.version !== 2 || !validFile('song', doc)) throw Error()
      panic()
      remember()
      songData = doc.data
      setTempo(songData.tempo)
      groove.value = songData.selected[0]
      drawPads()
      message('APC song loaded. The player uses slots 1, 2 and 10. Other slots are preserved.')
    } catch {
      if (!disposed) message('Open a miniMIDI APC version 2 song. The current loop is unchanged.')
    }
  }
  // Assign time down each beat column in the standard 32-step view.
  buttons(
    'beats',
    range(8).map(() => document.createElement('span')),
  )
  function showHead() {
    for (const [i, b] of [...$('beats').children].entries())
      b.classList.toggle('now', i === Math.floor(head / 4))
    if (view === 'Steps')
      for (const b of surface.children) b.classList.toggle('now', Number(b.dataset.step) === head)
  }
  function changeView(name) {
    view = name
    if (view === 'Drums') part = 9
    else if (view !== 'Steps') part = 0
    drawPads()
  }
  const views = ['Notes', 'Chords', 'Drums', 'Strip', 'Steps']
  buttons(
    'views',
    views.map((name) => button(name, () => changeView(name))),
  )
  function pad(text, p, notes, row, v) {
    const b = button(text)
    b.hit = { p, notes, v }
    b.dataset.row = row
    b.setAttribute(
      'aria-label',
      (p === 9 ? text : notes.map(noteText).join(' ')) + (v ? ' velocity ' + v : ''),
    )
    return b
  }
  function drawPads() {
    for (const [i, b] of [...$('views').children].entries()) pressed(b, views[i] === view)
    const root = 12 * (octave + 1) + Number($('rootKey').value)
    const scale = scales[$('scaleName').selectedIndex]
    const degree = (i) => root + 12 * Math.floor(i / 7) + scale[i % 7]
    const grid = []
    surface.classList.toggle('ribbon', view === 'Strip')
    if (view === 'Strip') {
      for (let i = 0; i < 15; i++) {
        const n = degree(i)
        grid.push(pad(chromatic[n % 12], 0, [n], i % 7 === 0 ? 2 : 1))
      }
    } else
      for (let row = 0; row < 4; row++)
        for (let col = 0; col < 8; col++) {
          if (view === 'Steps') {
            const s = col * 4 + row
            const hits = partPattern(part)[s]
            const b = button(String(s + 1), () => {
              remember()
              const on = !hits.length
              partPattern(part)[s] = on ? stamp.get(part).map((n) => ({ n, v: velocity() })) : []
              if (on) {
                wake()
                preview(part, stamp.get(part))
              }
              drawPads()
              surface.children[row * 8 + col].focus({ preventScroll: true })
            })
            b.dataset.step = s
            b.dataset.row = row
            b.setAttribute(
              'aria-label',
              'Step ' + (s + 1) + ' ' + hits.map((h) => noteText(h.n)).join(' '),
            )
            pressed(b, hits.length > 0)
            grid.push(b)
          } else if (view === 'Drums') {
            grid.push(pad(drums[col], 9, [kit[col]], row, [125, 101, 78, 53][row]))
          } else if (view === 'Chords') {
            const n = degree(col),
              third = degree(col + 2),
              fifth = degree(col + 4),
              seventh = degree(col + 6)
            const minor = third - n === 3 ? 'm' : ''
            const chord = chromatic[n % 12] + (fifth - n === 6 ? '°' : minor)
            const labels = [
              chord + (seventh - n === 11 ? '△' : '7'),
              chord,
              chromatic[n % 12] + '⁵',
              noteText(n - 24),
            ]
            const tones = [
              [n, third, fifth, seventh],
              [n, third, fifth],
              [n - 12, fifth - 12],
              [n - 24],
            ]
            grid.push(pad(labels[row], row === 3 ? 1 : 0, tones[row], row))
          } else {
            const n = degree((3 - row) * 5 + col) - 12
            grid.push(pad(noteText(n), 0, [n], row))
          }
        }
    surface.replaceChildren(...grid)
    $('clearTrack').textContent = 'Clear ' + names[parts.indexOf(part)].toLowerCase()
    const hint = $('hint')
    if (view === 'Steps') {
      const select = document.createElement('select')
      select.setAttribute('aria-label', 'Edit loop part')
      addOptions(select, names)
      select.selectedIndex = parts.indexOf(part)
      select.onchange = () => {
        part = parts[select.selectedIndex]
        drawPads()
      }
      hint.replaceChildren(
        select,
        ' Tap a step to add or remove ' +
          stamp.get(part).map(noteText).join(' + ') +
          '. Play to change the stamp.',
      )
    } else
      hint.textContent = {
        Notes: 'Slide across pads or keys. Play A W S E D F T G Y H U J K on a computer.',
        Chords: 'Sevenths, triads, fifths and bass. Try Hold with Arp.',
        Strip: 'Slide across two octaves. Start high for a stronger attack, low for a softer one.',
        Drums: 'Play harder at the top, softer at the bottom. Rec overdubs the loop.',
      }[view]
    showHead()
  }
  function drawKeys() {
    $('octave').textContent = 'C' + octave
    $('down').disabled = octave <= 2
    $('up').disabled = octave >= 6
    let white = 0
    const list = range(25).map((i) => {
      const n = (octave + 1) * 12 + i
      const black = [1, 3, 6, 8, 10].includes(i % 12)
      const b = pad(black ? '' : i % 12 === 0 ? noteText(n) : chromatic[i % 12], 0, [n], 0)
      b.className = black ? 'black' : 'white'
      b.style.left = ((white - (black ? 0.31 : 0)) * 100) / 15 + '%'
      b.title = noteText(n) + (keys[i] ? ' · ' + keys[i].toUpperCase() : '')
      if (!black) white++
      return b
    })
    piano.replaceChildren(...list)
    drawPads()
  }
  $('down').onclick = () => {
    octave--
    drawKeys()
  }
  $('up').onclick = () => {
    octave++
    drawKeys()
  }
  $('scaleName').onchange = $('rootKey').onchange = drawPads
  const touch = (id, b, y) => {
    if (!b?.hit || pointers.get(id) === b) return
    if (pointers.has(id)) finish(id)
    pointers.set(id, b)
    const { p, notes, v } = b.hit
    const box = view === 'Strip' && b.parentElement === surface ? b.getBoundingClientRect() : null
    const force = box
      ? clamp(Math.round(124 - (96 * (y - box.top)) / box.height), 1, 127)
      : (v ?? velocity())
    strike(id, p, notes, force)
  }
  for (const area of [surface, piano]) {
    listen(area, 'pointerdown', (e) => {
      if (!e.target.hit || e.button !== 0) return
      e.preventDefault()
      area.setPointerCapture(e.pointerId)
      touch('p' + e.pointerId, e.target, e.clientY)
    })
    listen(area, 'pointermove', (e) => {
      const id = 'p' + e.pointerId
      if (!pointers.has(id)) return
      touch(id, document.elementFromPoint(e.clientX, e.clientY), e.clientY)
    })
    for (const event of ['pointerup', 'pointercancel', 'lostpointercapture'])
      listen(area, event, (e) => {
        const id = 'p' + e.pointerId
        if (pointers.delete(id)) finish(id)
      })
    listen(area, 'click', (e) => {
      if (e.detail || !e.target.hit) return
      const { notes, p, v } = e.target.hit
      const key = 'accessible' + previewId++
      strike(key, p, notes, v ?? velocity())
      if (p !== 9) active.get(key).timer = setTimeout(() => finish(key), 380)
    })
  }
  function expand(on) {
    stage.classList.toggle('expanded', on)
    document.body.classList.toggle('full-stage', on)
    const b = $('expand')
    b.textContent = on ? '×' : '⛶'
    b.title = on ? 'Exit instrument view' : 'Expand instrument'
    b.setAttribute('aria-label', b.title)
  }
  $('expand').onclick = () => expand(!stage.classList.contains('expanded'))
  listen(window, 'keydown', (e) => {
    if (e.key === 'Escape') {
      panic()
      expand(false)
      return
    }
    if (
      e.repeat ||
      e.ctrlKey ||
      e.altKey ||
      e.metaKey ||
      e.target.matches('input,select,textarea,[contenteditable]')
    )
      return
    const i = keys.indexOf(e.key.toLowerCase())
    if (i === -1) return
    e.preventDefault()
    strike('k' + e.code, 0, [(octave + 1) * 12 + i], velocity())
  })
  listen(window, 'keyup', (e) => finish('k' + e.code))
  listen(window, 'blur', panic)
  listen(window, 'pagehide', panic)
  listen(document, 'visibilitychange', () => {
    if (document.hidden) panic()
  })
  const canvas = $('scopeLive'),
    ctx = canvas.getContext('2d')
  const wave = new Float32Array(1024)
  let last = 0
  function redraw(time) {
    animation = requestAnimationFrame(redraw)
    if (time - last < 32) return
    last = time
    const analyser = audio.scope()
    if (analyser) analyser.getFloatTimeDomainData(wave)
    else wave.fill(0)
    ctx.clearRect(0, 0, 320, 90)
    ctx.strokeStyle = '#71f4c3'
    ctx.lineWidth = 2
    ctx.beginPath()
    for (let x = 0; x < 320; x++) ctx.lineTo(x, 45 + clamp(wave[x * 2] * 215, -43, 43))
    ctx.stroke()
    const played = new Set(audio.voices().map((v) => v.note))
    const sounding = parts.map(() => new Set())
    for (const g of active.values()) for (const h of g.hits) sounding[parts.indexOf(g.p)].add(h.n)
    if (muted) for (const n of sounding[0]) played.add(n)
    const label =
      [
        muted ? 'Muted' : '',
        tickLabel(),
        [...played].slice(0, 5).map(noteText).join(' ') ||
          (!playing && sounding[2].size ? 'Drums' : !playing && sounding[1].size ? 'Bass' : ''),
      ]
        .filter(Boolean)
        .join(' · ') || 'Ready'
    if ($('notes').textContent !== label) $('notes').textContent = label
    for (const b of [...surface.children, ...piano.children]) {
      if (!b.hit) continue
      const { p, notes } = b.hit
      b.classList.toggle(
        'lit',
        notes.every((n) => sounding[parts.indexOf(p)].has(n) || (p === 0 && played.has(n))),
      )
    }
  }
  drawKeys()
  updateSound()
  transport()
  redraw(0)
  return {
    panic,
    muted: () => muted,
    dispose() {
      disposed = true
      lastSong = { tempo: selection.tempo, song: songData }
      events.abort()
      cancelAnimationFrame(animation)
      expand(false)
      panic()
      audio.dispose()
    },
  }
}

// Keep the take when revisiting a wizard step in this tab.
let lastSong, lastTake
