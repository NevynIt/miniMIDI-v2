// Interpret the receiver's ordered frame trace on the desk's monitor.
// Internal programs select a voice for new notes. Keep the original voice
// for releases across a change. Pan also moves notes already sounding.
function scoreMonitor(ctx, bus) {
  const monitor = new Monitor(ctx, bus);
  const keys = new Map(), programs = new Map();
  let instrument = 0;
  function controls(frame, patch, pan) {
    instrument = patch;
    for (const tr of [5, 7])
      monitor.strips[tr].pan.pan.setTargetAtTime(pan / 10000, frame / 48000, 0.006);
  }
  function send(frame, track, status, a, b, source, port) {
    const type = status & 240, channel = status & 15, t = frame / 48000;
    const lane = [track, port, channel, source].join('/');
    if (type === 192) return programs.set(lane, a);
    // Bass, bell and two keyboard colours. A program is only the default
    // colour where the rack has no direct slot selection.
    const patch = instrument || ((programs.get(lane) ?? source) % 2 ? 11 : 10);
    let voice = track === 2 ? 4 : track === 5 || patch === 11 ? 5 : 7;
    const pedal = source * 16 + channel;
    const emit = tr => monitor.send([frame, 0, tr, port, status, a, b, source], t, pedal);
    if (type === 176) return emit(voice);
    const key = lane + '/' + a;
    const held = keys.get(key) || [];
    if (type === 144 && b) {
      held.push(voice);
      keys.set(key, held);
    } else if (type === 128 || type === 144) {
      if (!held.length) return;
      voice = held.shift();
      if (!held.length) keys.delete(key);
    } else return;
    emit(voice);
  }
  return {controls, send};
}
