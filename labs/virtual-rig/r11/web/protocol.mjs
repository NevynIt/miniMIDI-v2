import {compatible, outputs, inputs, valid, attack} from './ports.js'
import {pitches} from './phrase.js'

export const protocol = 'minimidi.r11'
export const delays = [0,12,35,80]
export const cables = outputs.flatMap(from=>inputs.filter(to=>compatible(from,to)).map(to=>from+'>'+to))
export const padKeys = [...pitches, ...Array.from({length:32},(_,i)=>48+i).filter(n=>!pitches.includes(n))]
export const steps = [0,15,30,45,60,75,90,100]
export const triplet = b=>Array.isArray(b) && b.length===3 && b.every(Number.isInteger) &&
  b[0]>=128 && b[0]<256 && b[1]>=0 && b[1]<128 && b[2]>=0 && b[2]<128

// Reserve channel 7 pad writes and channel 16 level readback for feedback.
// Even a byte-for-byte reflection cannot re-enter either input.
export const isReturn = b=>triplet(b) && (valid('lights',b) || (b[0]===0xbf && b[1]===7))
export const isControl = b=>triplet(b) && b[0]===0xb0 &&
  (b[1]===7 || (b[1]===48 && [1,2,3,125,126,127].includes(b[2])))
export const isNote = b=>valid('keys',b) && !isReturn(b)
export const levelWrite = n=>[0xbf,7,n]
export function applyLevel(current,[,cc,n]) {
  const request = cc===7 ? n : current+(n<64 ? n : n-128)
  return Math.max(0,Math.min(100,request))
}

export function gesture(panel, b) {
  if (!triplet(b) || isReturn(b)) return
  if (isControl(b)) return b
  if (!panel) return isNote(b) ? b : undefined
  if (![0x90,0x80].includes(b[0]) || b[1]>=40) return
  if (b[1]>=32) return attack(b) ? [0xb0,7,steps[b[1]-32]] : undefined
  return [b[0],padKeys[b[1]],b[2]]
}

// An invitation stays in the URL fragment and is sent only in the join frame.
export const roomId=/^[0-9a-f]{32}$/
