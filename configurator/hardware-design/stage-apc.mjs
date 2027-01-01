import { mountPanel, surfaceProgram } from './stage-standard.mjs'
import { standard } from './transfer.mjs'

const $ = (id) => document.getElementById(id)
let mount, session

// The live page and the wizard share mountPanel. Bind it once per page so
// the controller retains keyboard focus and the user's label preference.
export function apcSurface(audio, player, controls, wake, panic, report, local) {
  if (!mount) {
    const device = document.createElement('apc-key-25')
    device.id = 'apc'
    $('apcMount').append(device)
    const panel = mountPanel(
      device,
      $('apcLabels'),
      $('apcTabs'),
      (cable, bytes) => session?.send(cable, bytes),
      (model, m) => session?.draw(model, m),
      (model, m) => session?.decorate(model, m),
    )
    mount = { device, panel }
  }
  const { device, panel } = mount
  function send(cable, bytes) {
    if (!audio.scope()) wake()
    const surface = audio.surface()
    local(cable, bytes)
    if (!audio.scope()) surface.block()
  }
  function tap(n) {
    send(1, [144, n, 127])
    send(1, [128, n, 0])
  }
  function draw({ slot, poly, active, bpm, hint }, m) {
    $('apcSlot').textContent =
      'Slot ' +
      padNumber(slot) +
      ' · ' +
      (active.join(' + ') || 'Silent') +
      ' · ' +
      poly +
      (poly === 1 ? ' note' : ' notes') +
      (controls.strict ? ' in' : '')
    $('apcUsage').textContent = controls.strict
      ? 'MIDI 1 → rack'
      : controls.custom
        ? 'Editor build'
        : '48 voices shared'
    $('apcHint').textContent = hint
    $('apcBpm').textContent = bpm + ' BPM'
    $('playLoop').textContent = m[91] ? '■ Stop' : '▶ Play loop'
    $('playLoop').setAttribute('aria-pressed', String(!!m[91]))
    $('overdub').setAttribute('aria-pressed', String(!!m[93]))
  }
  session = {
    send,
    draw,
    decorate(model, m) {
      if (controls.strict && !controls.custom) player.bank?.describe(model, m)
    },
  }
  const own = session
  function paint(force = false) {
    device.velocity = +$('velocity').value
    const frame = audio.surface().frame()
    panel.paint(frame, force || session?.state !== player.bank?.state())
    if (session) session.state = player.bank?.state()
    return frame[91] ? frame[50] : -1
  }
  function reset() {
    device.releaseAll()
    $('apcChord').setAttribute('aria-pressed', 'false')
  }
  $('playLoop').onclick = () => tap(91)
  $('overdub').onclick = () => tap(93)
  $('apcChord').onclick = () => {
    const held = $('apcChord').getAttribute('aria-pressed') !== 'true'
    for (const n of [60, 64, 67]) send(0, [held ? 144 : 128, n, held ? device.velocity : 0])
    $('apcChord').setAttribute('aria-pressed', String(held))
  }
  $('apcEditor').href = new URL('native/?designer=editor&instrument=apc', standard)
  let revision = 0
  const file = $('apcBuild')
  file.onchange = async () => {
    const selected = file.files[0]
    file.value = ''
    if (!selected) return
    const request = ++revision
    try {
      const bytes = await selected.arrayBuffer()
      if (session !== own || request !== revision) return
      const next = await surfaceProgram(bytes, false)
      if (session !== own || request !== revision) {
        next.close()
        return
      }
      panic()
      player.custom?.close()
      player.custom = next
      const limits = $('limits')
      if (!limits.querySelector('[value=custom]')) {
        limits.add(new Option('Editor build', 'custom'))
        limits.add(new Option('Editor → rack', 'custom-rack'))
      }
      limits.value = 'custom'
      limits.onchange()
      report('APC Live · ' + selected.name + ' · loaded locally')
    } catch (error) {
      if (session === own && request === revision) report('Cannot load APC build. ' + error.message)
    }
  }
  paint(true)
  const view = ['a', 'b', 'assign', '32', 'midi', 'audio', 'files', 'system'].indexOf(
    new URLSearchParams(location.search).get('view'),
  )
  if (view >= 0) {
    // Navigation before the first gesture must not unlock audio.
    session.send = (c, b) => audio.surface().send(c, b)
    panel.show(view)
    audio.surface().block()
    session.send = send
    paint(true)
  }
  return {
    paint,
    reset,
    dispose() {
      session = null
      player.custom?.close()
    },
  }
}
