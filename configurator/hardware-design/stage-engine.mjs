export { openRack, preparePlayer, performanceRack } from './stage-standard.mjs'

// Load the existing song library and the controller used by Standard APC Live.
let loading, panelLoading
export async function prepareStage(base, apc) {
  function script(name) {
    return new Promise((resolve, reject) => {
      const s = document.createElement('script')
      s.async = false
      s.src = new URL(name + '.js', base)
      s.onload = resolve
      s.onerror = () => reject(Error('Could not load ' + name + '. Reload to reconnect.'))
      document.head.append(s)
    })
  }
  await (loading ??= Promise.all(['model', 'chains', 'rack-model', 'examples'].map(script)))
  if (apc) await (panelLoading ??= Promise.all(['../apc-key-25', 'captions'].map(script)))
}
export function starterSong(tempo) {
  const song = emptySong(tempo)
  for (const [index, name] of ['Reed', 'Pulse', 'Chapel'].entries()) {
    const data = makeExample(examples.findIndex((e) => e.name === name)).song
    for (const slot of [0, 1, 9]) song.patterns[slot][index] = data.patterns[slot][0]
  }
  return song
}
