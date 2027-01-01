// Use the same classic scripts as the standard APC page. Keep them out of the
// critical path for shopping, editing the GPIO map and exporting the design.
let loading
export function prepareStage(base) {
  return (loading ??= Promise.all(
    ['model', 'chains', 'rack-model', 'rack-player', 'rack-voices', 'engine'].map(
      (name) =>
        new Promise((resolve, reject) => {
          const s = document.createElement('script')
          s.async = false
          s.src = new URL(name + '.js', base)
          s.onload = resolve
          s.onerror = () => reject(Error('Could not load ' + name + '. Reload to reconnect.'))
          document.head.append(s)
        }),
    ),
  ))
}

// The keyboard supplies musical notes after surface decoding. Transport and
// accompaniment live here, outside the user's firmware and exported rack.
export function performanceRack(selection, controls) {
  const player = rackPlayer()
  let api,
    analyser,
    filter,
    delay,
    echo,
    master,
    wires = []
  function disconnect() {
    player.attach(null)
    for (const node of wires) node.disconnect()
    wires = []
    analyser = api = null
  }
  function attach(next) {
    disconnect()
    if (!next) return
    const { context, gain, output } = next
    master = gain(1)
    filter = context.createBiquadFilter()
    delay = context.createDelay(1)
    echo = gain(0)
    analyser = context.createAnalyser()
    analyser.fftSize = 1024
    const limiter = context.createDynamicsCompressor()
    const feedback = gain(0.34)
    master.connect(filter).connect(limiter).connect(analyser).connect(output)
    filter.connect(delay).connect(echo).connect(limiter)
    delay.connect(feedback).connect(delay)
    wires = [master, filter, delay, feedback, echo, limiter, analyser]
    api = { ...next, output: master }
    mix()
    player.attach(api)
  }
  function mix() {
    if (!api) return
    const t = api.context.currentTime
    master.gain.setTargetAtTime(+controls.volume.value / 100, t, 0.012)
    filter.frequency.setTargetAtTime(120 * 160 ** (controls.cutoff.value / 100), t, 0.015)
    delay.delayTime.setTargetAtTime(30 / controls.tempo, t, 0.012)
    echo.gain.setTargetAtTime(+controls.wet.value / 150, t, 0.012)
  }
  function graph() {
    const m = RackModel
    const rack = m.blank('Browser performance')
    const add = (key) => m.add(rack, key)
    const link = (from, out, to, input) => m.wire(rack, from.id, out, to.id, input)
    let src = add('midiIn')
    const midi = selection.midi.filter((key) => key !== 'arp' || controls.arp)
    if (controls.arp && !midi.includes('arp')) midi.push('arp')
    for (const key of midi) {
      const node = add(key)
      if (key === 'arp') node.values.bpm = controls.tempo
      Object.assign(node.values, controls.midi[key])
      link(src, 'out', node, key === 'arp' ? 'notes' : 'in')
      src = node
    }
    const sounds = controls.tone.value === 'rack' ? selection.sounds : [controls.tone.value]
    const layers = sounds.map((key) => {
      const node = add(key)
      link(src, 'out', node, 'notes')
      node.values.level = Math.max(1, Math.floor(90 / sounds.length))
      return node
    })
    let end = layers[0],
      pin = 'sound'
    if (layers.length > 1) {
      end = add('audioChannel')
      for (const node of layers) link(node, 'sound', end, 'in')
      pin = 'out'
    }
    for (const key of [...(controls.fx ? selection.effects : []), 'audioOut']) {
      const node = add(key)
      link(end, pin, node, 'in')
      end = node
      pin = 'out'
    }
    player.load(m.compile(rack))
    mix()
  }
  engine.useGraph({ attach, panic: player.panic })
  graph()
  function start() {
    if (!api) engine.enable(true)
    else engine.wake()
  }
  function play(part, n, v) {
    if (!api) return () => {}
    if (part === 0) {
      const key = {}
      player.press(key, n, v)
      return () => player.release(key)
    }
    // Standard bank voices. The drum part uses GM note numbers in the song.
    const drum = { 36: 24, 38: 25, 42: 26, 46: 58, 39: 57, 45: 27, 50: 59, 56: 56 }
    return api.render(part === 1 ? 15 : (drum[n] ?? 28), n, v, master)
  }
  function silence() {
    player.panic()
    engine.enable(false)
  }
  return {
    start,
    mix,
    graph,
    play,
    silence,
    voices: player.voices,
    scope: () => analyser,
    dispose() {
      silence()
      engine.useGraph(null)
    },
  }
}

export function starterSong(tempo) {
  const data = emptySong(tempo)
  function put(track, p, step, notes, v) {
    data.patterns[track][p][step] = notes.map((n) => ({ n, v }))
  }
  // Three two-bar phrases. D and E are free for takes.
  const changes = [
    [
      [60, 64, 67, 71],
      [59, 62, 67],
      [57, 60, 64, 67],
      [57, 60, 64, 65],
    ],
    [
      [57, 60, 64],
      [55, 59, 62],
      [53, 57, 60],
      [55, 59, 62],
    ],
    [
      [62, 65, 69],
      [62, 65, 67, 71],
      [60, 64, 67],
      [59, 62, 64, 67],
    ],
  ]
  changes.forEach((phrase, p) => {
    phrase.forEach((chord, i) => {
      const at = i * 8
      const root = [
        [48, 43, 45, 41],
        [45, 43, 41, 43],
        [38, 43, 48, 40],
      ][p][i]
      put(1, p, at, [root], 94)
      put(1, p, at + (p === 1 ? 4 : 6), [root + 12], 68)
      if (p === 0) {
        put(0, p, at, chord, 74)
        put(0, p, at + 3, [chord[1] + 12], 64)
        put(0, p, at + 6, [chord[2] + 12], 76)
      } else if (p === 1) {
        for (const [j, k] of [0, 2, 1, 2].entries())
          put(0, p, at + j * 2, [chord[k] + (j === 3 ? 12 : 0)], 85 - j * 6)
      } else {
        put(0, p, at + 2, chord, 76)
        put(0, p, at + 5, chord, 56)
      }
    })
    for (let i = 0; i < 32; i += 2) {
      const beat = i % 8
      const kick = beat === 0 || (p === 1 && beat === 4) || (p === 2 && beat === 6)
      put(
        9,
        p,
        i,
        [...(kick ? [36] : []), ...(beat === 4 ? [p === 1 ? 39 : 38] : []), i % 16 === 14 ? 46 : 42],
        kick ? 90 : beat === 4 ? 79 : 49,
      )
    }
  })
  return data
}
