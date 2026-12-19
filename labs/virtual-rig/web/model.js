import { bank } from './lib/bank.js'

export const inputs = ['APC keys', 'APC pads', 'Kick', 'Clap', 'Hats', 'Rim', 'Bass', 'Pluck', 'Pad', 'Lead']
export const buses = ['Left', 'Right', 'Send X', 'Send Y']
export const effects = ['Off', 'Echo', 'Reverb', 'Drive']
export const slots = ['01','02','03','04','05','X','Y','M']
export const available = row => row < 5 ? 15 : row === 5 ? 11 : 3
export const stripName = (rig, i) => i >= 5 ? ['Return X','Return Y','Master'][i-5] :
  rig.players[i] ? bank[rig.players[i].kind].name : 'Empty'
export const channel = () => ({ level: 80, pan: 64, mute: false, solo: false, routes: 3, fx: 0 })
export function voice(kind) {
  return { kind, cc: Object.fromEntries(bank[kind].knobs.map(([cc, , value]) => [cc, value])) }
}
export const clock = () => performance.timeOrigin + performance.now()
