import { wave } from '../native/sampler/samples.js'
import { wav } from '../native/sampler/indexer.js'
import { importFiles, openBank, miniMidi } from '../native/sampler/render.js'

// Browser HAL. Reuse the sampler lab's validated WAV offsets. Descriptors
// share the board's layout. Each preview supplies actual PCM to the MM2 group.
export async function mediaImage(mounts, files) {
  if (!mounts?.length) return null
  let size = 16
  const windows = []
  for (const s of mounts) {
    const file = files?.[s.id]
    if (!file) continue
    if (!(file instanceof File)) throw Error('Choose a local WAV file.')
    const w = await wav(file)
    if (w.rate < 8000 || w.rate > 96000 || !w.frames) throw Error('Use 8–96 kHz PCM WAV.')
    if (!s.stream && w.frames * 2 + 32 > s.kib * 1024)
      throw Error(
        s.path +
          ' needs ' +
          Math.ceil((w.frames * 2 + 32) / 1024) +
          ' KiB. Increase its sample budget or choose WAV one-shot for streaming.',
      )
    const offset = size
    size += 32 + Math.ceil(w.frames / 2) * 4
    if (size > 32 * 1024 * 1024)
      throw Error('Browser preview exceeds 32 MiB. Keep the SD path and clear the local preview.')
    windows.push({ slot: mounts.indexOf(s), offset, w, file, root: s.root })
  }
  if (!windows.length) return null
  const buf = new Uint8Array(size)
  const table = new Uint32Array(buf.buffer, 0, 4)
  for (const { slot, offset, w, file, root } of windows) {
    table[slot] = offset
    new Uint32Array(buf.buffer, offset, 8).set([w.frames, w.rate, w.frames, root, w.frames])
    const data = new DataView(
      await file.slice(w.offset, w.offset + w.size * w.frames).arrayBuffer(),
    )
    const dst = new Int16Array(buf.buffer, offset + 32, w.frames)
    for (let i = 0; i < w.frames; i++) {
      const n = (i + 1) * w.size - 2
      const x = data.getInt16(n, true)
      dst[i] = w.channels === 1 ? x : Math.trunc((x + data.getInt16(n - w.size / 2, true)) / 2)
    }
  }
  return buf
}

// Render from the files attached to this layer. A second imported bank
// must never replace a different layer's selected program.
export async function sampleImport({ files, index, key, limit = 48000 }) {
  let library
  if (files) {
    const { paths, files: map } = await importFiles(files)
    const source = paths.find((p) => /\.(sf2|dspreset|cpb|ncs)$/i.test(p)) || paths[0]
    if (!source) throw Error('Choose a sampler bank.')
    library = await openBank(map, source)
    if (index === undefined) return { source, programs: library.index.presets.map((p) => p.title) }
  }
  if (!library || !library.index.presets[index] || !Number.isInteger(key) || key < 0 || key > 127)
    throw Error('Choose a sampler program and root key.')
  const { left, right } = await miniMidi(library, index, key, 110)
  if (!Number.isInteger(limit) || limit < 1 || limit > 48000)
    throw Error('Choose a valid sample budget.')
  const frames = Math.min(left.length, limit)
  const pcm = new Int16Array(frames)
  let peak = 0
  for (let i = 0; i < frames; i++) {
    const x = Math.round(Math.max(-1, Math.min(1, (left[i] + right[i]) * 0.5)) * 32767)
    peak = Math.max(peak, Math.abs(x))
    pcm[i] = Math.round(x * Math.min(1, (frames - i - 1) / 192))
  }
  if (!peak) throw Error('No audio at this key. Choose another program or key.')
  return new File(
    [wave(new Uint8Array(pcm.buffer), 48000)],
    'Program-' + (index + 1) + '-' + key + '.wav',
    { type: 'audio/wav' },
  )
}
