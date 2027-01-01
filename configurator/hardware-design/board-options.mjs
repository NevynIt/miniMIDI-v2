// Adapt the recipe only where a complete pin and USB map already exists.
import { estimate, money } from './build-cost.mjs'
import { builds, boards } from './bench.mjs'
import { computers } from './bench-zeroes.mjs'

const common = ['zero', 'yd', 'pico', 'pico2', 'z2350']
const pi = ['pi2040', 'pi2350']
const linux = ['linux', 'linux2']

export function boardOptions(b) {
  const has = (k) => b.fit.includes(k)
  if (has('peer')) return [b.board]
  if (b.linux) return linux
  if (has('hat') || !b.features.includes('pc')) return [b.board]
  const options = [...common]
  // WeAct reserves the GP8/9 pair for TDM and has no button terminals in this profile.
  if (!['keys', 'key', 'dial'].some(has)) options.push('weact')
  if (b.fit.every((k) => ['pc', 'host'].includes(k))) options.push('usbC')
  if (has('card') && b.fit.every((k) => ['pc', 'host', 'card', 'oled', 'line'].includes(k)))
    options.push(...pi)
  return options
}

export function selectBoard(reference, board) {
  if (!board || board === reference.board) return reference
  if (!boardOptions(reference).includes(board)) throw Error('No matching pin map for this board.')
  const fit = reference.fit.filter((k) => k !== 'pc')
  if (computers[board] && reference.features.includes('pc')) fit.unshift('pc')
  const name = reference.name.replace(/^WeAct /, '').replace(/^./, (c) => c.toUpperCase())
  let trial = reference.trial
  if (reference.number === '15')
    trial = 'Play a bell through the stereo line output. Check left and right separately.'
  if (reference.number === '17')
    trial = 'Use the powered hub and USB sound card for stereo playback. Keep local I²S disabled.'
  if (reference.number === '39')
    trial = 'Transform a chord into an arpeggio and route it back to the computer over USB MIDI.'
  if (reference.number === '42')
    trial =
      'Choose a short pattern on the HAT and play it through a USB audio adapter. Start with one voice.'
  if (reference.number === '43')
    trial = 'Rehearse a bass part with APC and USB audio. The original Zero has no onboard Wi-Fi.'
  return { ...reference, board, fit, name, trial, reference: reference.board }
}

export function readSelection(number, params) {
  const original = builds.find((b) => b.number === number)
  if (!original) return {}
  const requested = params.get('board')
  const invalid = requested && !boardOptions(original).includes(requested)
  const build = selectBoard(original, invalid ? null : requested)
  return {
    original,
    build,
    invalid: !!invalid || (params.get('pins') === 'sides' && build.board !== 'zero'),
  }
}
export function boardSuffix(b, sides) {
  return (b.reference ? '&board=' + b.board : '') + (sides ? '&pins=sides' : '')
}

export function buildFolder(b, sides) {
  return b.number + '/' + (b.reference ? 'boards/' + b.board + '/' : '') + (sides ? 'sides/' : '')
}

export function boardPicker(reference, b, onSelect) {
  const box = document.createElement('div')
  box.className = 'board-picker'
  const choices = boardOptions(reference)
    .map((key) => ({ key, cost: estimate(selectBoard(reference, key)).total }))
    .sort((a, b) => a.cost - b.cost)
  const note = document.createElement('div')
  if (choices.length === 1) {
    note.textContent = b.fit.includes('peer')
      ? 'Fixed board pair · the R9 clock and lane map requires WeAct and YD.'
      : b.fit.includes('hat')
        ? 'Fixed board · this HAT needs the RP2350-PiZero header and storage map.'
        : 'Fixed board · this host-only build uses the two USB-C sockets for separate data and power roles.'
    box.append(note)
    return box
  }
  const label = document.createElement('label')
  label.append('Board · parts subtotal')
  const select = document.createElement('select')
  select.id = 'build-board'
  const shortName = (key) => boards[key].replace('Waveshare ', '').replace('Raspberry Pi Pico', 'Pico')
  for (const { key, cost } of choices) select.add(new Option(shortName(key) + ' · ' + money(cost), key))
  select.value = b.board
  select.onchange = () => onSelect(select.value)
  label.append(select)
  const difference = estimate(b).total - estimate(reference).total
  const delta =
    difference === 0
      ? 'Same subtotal as'
      : money(Math.abs(difference)) + (difference < 0 ? ' less than' : ' more than')
  note.textContent = b.reference
    ? delta + ' ' + shortName(reference.board) + '. Check the updated wiring and power notes.'
    : 'Choose another board to update wiring and cost.'
  if (b.board === 'yd') note.textContent += ' The YD price is a wholesale reference.'
  box.append(label, note)
  return box
}
