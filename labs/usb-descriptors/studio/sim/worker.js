// The audio thread lends us a packet at a time. Rendering only on demand
// keeps Lua, sequencer and synth on the same timeline, even in a hidden tab.
const pico = StudioModule();
let pipe,
  input,
  clips,
  cursor,
  spent = 0,
  duration = 0,
  gaps = 0,
  gapBase = 0;
const frames = 256;
function fill(packet) {
  const pcm = packet.pcm;
  const start = performance.now();
  for (let offset = 0; offset < pcm.length; offset += 128) {
    if (clips) {
      for (let i = 0; i < 128; i++) {
        const sample = clips[i & 1][cursor] * 32768;
        input[i] = Math.max(-32768, Math.min(32767, Math.round(sample)));
        if (i & 1 && ++cursor === clips[0].length) cursor = 0;
      }
    }
    const p = pico._render() / 2;
    pcm.set(pico.HEAP16.subarray(p, p + 128), offset);
  }
  spent += performance.now() - start;
  duration += frames / 48;
  gaps = packet.gaps;
  pipe.postMessage(packet, [pcm.buffer]);
}
function init(data) {
  const base = pico._storage();
  if (data.boot && data.boot.length <= 18432) pico.HEAPU8.set(data.boot, base);
  if (!pico._start()) throw Error("The Studio engine could not start.");
  const pos = pico._playback() / 2;
  input = pico.HEAP16.subarray(pos, pos + 128);
  pipe = data.port;
  pipe.onmessage = ({ data }) => fill(data);
  postMessage({ ready: true });
}
onmessage = ({ data }) => {
  if (data.port) return init(data);
  if (data.packets) {
    for (let i = 0; i < data.packets; i++) fill({ pcm: new Int16Array(frames * 2), gaps: 0 });
    return;
  }
  if (data.midi) return pico._midi(...data.midi);
  if ("clips" in data) {
    clips = data.clips;
    cursor = 0;
    input.fill(0);
    return;
  }
  const { line, raw } = data;
  let answer = pico.ccall("command", "string", ["string", "number"], [line, +raw]);
  const reply = {};
  if (!raw && line === "status") {
    const s = JSON.parse(answer);
    s.sim = true;
    s.renderMs = spent;
    s.audioMs = duration;
    s.gaps = gaps - gapBase;
    answer = JSON.stringify(s);
  } else if (!raw && answer === "OK") {
    if (line === "clear") gapBase = gaps;
    if (line === "boot save" || line === "boot clear") {
      const ptr = pico._saved();
      // MMS1 stores its total byte length at offset 12.
      reply.boot = ptr ? pico.HEAPU8.slice(ptr, ptr + pico.HEAPU32[(ptr + 12) / 4]) : null;
    }
  }
  postMessage({ ...reply, answer });
};
