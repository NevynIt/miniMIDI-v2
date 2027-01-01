// Both APC Live and Firmware Designer mount this same panel. It forwards
// MIDI unchanged. The compiled programs decide what a gesture does.
import { views, address, describe, kitKeys } from './labels.js'
import { lamps, lamp } from './io.js'

export function batch(queue) {
  const events = []
  let at, pressed
  for (const event of queue) {
    if (events.length === 240) break
    const { cable, bytes } = event
    const [status, n, v] = bytes,
      kind = status & 240
    if (cable !== 1 && (kind === 144 || kind === 128)) {
      const key = (cable << 8) | n
      if (kind === 144 && v) {
        at ??= event.at
        ;(pressed ??= new Set()).add(key)
      } else if (pressed?.has(key)) {
        // Give a short tap at least one audible block before its release.
        break
      }
    }
    events.push(cable, ...bytes)
  }
  queue.splice(0, events.length / 4)
  return { events, at }
}

export function mountPanel(apc, checkbox, nav, send, report, decorate) {
  let last, model
  const captions = initCaptions(apc, checkbox, {
    address,
    controls: () => model.controls,
    repaint: () => {
      if (last) paint(last, true)
    },
    preference: () => {
      try {
        return localStorage.getItem('minimidi.apc.live.labels')
      } catch {
        return null
      }
    },
  })
  const paintKit = kitKeys(apc)
  apc.addEventListener('midioutput', (e) => send(e.detail.cable, e.detail.bytes))
  function tap(n) {
    send(1, [144, n, 127])
    send(1, [128, n, 0])
  }
  function show(i) {
    if (i === 7) {
      if (!last?.[55]) tap(98)
      tap(address(6))
    } else if (i === 3) {
      if (last?.[40] !== 2 || last[55]) tap(66)
      if (last?.[72]) tap(66)
    } else if (i > 1) tap(63 + i)
    else {
      tap(64)
      if (last?.[41] !== i) tap(85)
    }
  }
  const tabs = views.map((title, i) => {
    const b = document.createElement('button')
    b.textContent = i === 3 ? '32 steps' : title
    b.onclick = () => show(i)
    nav.append(b)
    return b
  })
  function paint(m, force = false) {
    if (!force && last && last.every((v, i) => v === m[i])) return
    model = describe(m)
    decorate?.(model, m)
    paintKit(m)
    for (const n of lamps) if (force || last?.[n] !== m[n]) apc.receive(1, lamp(n, m[n]))
    last = m
    const { labels, view } = model
    tabs.forEach((b, i) =>
      b.setAttribute('aria-pressed', String(i === view && !m[55] && (i !== 3 || !m[72]))),
    )
    for (let i = 0; i < 40; i++) {
      const detail = view === 3 && !m[55] && !m[72] && i >= 8
      const caption = detail
        ? 'Step ' + (i - 7) + ' · ' + (m[address(i)] & 128 ? 'Lit' : 'Empty')
        : labels[i]
      captions.paintPad(i, { name: labels[i] || '' }, caption)
    }
    captions.controls()
    report(model, m)
  }
  return { show, paint }
}
