// Take a mono copy of the synth's master bus inside the test browser. No microphone.
const assert = require('node:assert/strict')
const fs = require('node:fs')

async function arm() {
  const script = `
    registerProcessor('tap', class extends AudioWorkletProcessor {
      process([input]) {
        if (input.length) this.port.postMessage(input[0])
        return true
      }
    })`
  const url = URL.createObjectURL(new Blob([script], { type: 'text/javascript' }))
  await audioContext.audioWorklet.addModule(url)
  URL.revokeObjectURL(url)
  const tap = new AudioWorkletNode(audioContext, 'tap', { numberOfOutputs: 0 })
  window.pcm = []
  tap.port.onmessage = ({ data }) => pcm.push(...data)
  window.masterTap.connect(tap)
  window.testTap = tap
}

async function save(page) {
  const samples = await page.evaluate(() => {
    masterTap.disconnect(testTap)
    return pcm
  })
  const start = samples.findIndex(x => x !== 0)
  const end = samples.findLastIndex(x => x !== 0)
  const frames = end - start + 1
  // 1860 ms of notes and a 25 ms release. Allow browser scheduling variation.
  assert.ok(start >= 0 && frames >= 48000 * 1.8 && frames < 48000 * 2.1, 'unexpected rendered duration')
  const wav = Buffer.alloc(44 + frames * 2)
  wav.write('RIFF')
  wav.writeUInt32LE(wav.length - 8, 4)
  wav.write('WAVEfmt ', 8)
  wav.writeUInt32LE(16, 16)
  wav.writeUInt16LE(1, 20)
  wav.writeUInt16LE(1, 22)
  wav.writeUInt32LE(48000, 24)
  wav.writeUInt32LE(96000, 28)
  wav.writeUInt16LE(2, 32)
  wav.writeUInt16LE(16, 34)
  wav.write('data', 36)
  wav.writeUInt32LE(wav.length - 44, 40)
  for (let i = 0; i < frames; i++) wav.writeInt16LE(Math.round(samples[start + i] * 32767), 44 + 2 * i)
  fs.writeFileSync('build/replay.wav', wav)
  return frames
}
module.exports = { arm, save }
