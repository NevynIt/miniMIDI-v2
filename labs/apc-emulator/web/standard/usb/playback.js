// Shared by APC Live and Board Live. The caller owns the playback timeline.
export function playPCM(pcm, rate, context, gain, next, now, lead, pump) {
  const buffer = context?.createBuffer(1, pcm.length, rate)
  const channel = buffer?.getChannelData(0)
  let peak = 0
  for (let i = 0; i < pcm.length; i++) {
    peak = Math.max(peak, Math.abs(pcm[i]))
    if (channel) channel[i] = pcm[i] / 32768
  }
  const t = now()
  const late = !!(buffer && next && next < t)
  if (!next || next < t || next > t + 0.1) next = t + lead
  if (buffer) {
    const src = context.createBufferSource()
    // Touch browsers can defer JS timers on the first finger down.
    if (pump) src.onended = pump
    src.buffer = buffer
    src.connect(gain)
    src.start(next)
  }
  return { peak, late, start: next, next: next + pcm.length / rate }
}
