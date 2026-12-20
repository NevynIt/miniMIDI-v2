// File and memory sinks only. Shared by the Node tests and the local A/B page.
const Print = (() => {
  const hz = 48000, frames = 883200;
  const names = ['mix','keys-a','keys-b','room','echo','bass','bell'];
  const stride = names.length * 2;
  const fields = ['frame','id','type','value','source','slot','effect','group','pan','colour',
    'feedback','held','guestA','guestB','pcB','pedal','ringing'];

  function engine(bytes) {
    const mod = new WebAssembly.Module(bytes);
    const wasm = new WebAssembly.Instance(mod, {}).exports;
    wasm._initialize();
    return wasm;
  }

  function bounce(wasm, version, block = 512) {
    const pcm = new Int16Array(frames * stride);
    const start = performance.now();
    if (wasm.start_print(version) !== frames) throw Error('Could not restore Afterimage.');
    for (let at = 0; at < frames; at += block) {
      const n = Math.min(block, frames - at);
      const p = wasm.print_block(n);
      if (!p) throw Error('Render stopped at frame ' + at);
      pcm.set(new Int16Array(wasm.memory.buffer, p, n * stride), at * stride);
    }
    const ms = performance.now() - start;
    const ptr = wasm.print_trace();
    if (!ptr) throw Error('Incomplete take.');
    const trace = new Int32Array(wasm.memory.buffer, ptr, wasm.print_rows() * fields.length).slice();
    return {pcm, trace, ms, bytes: wasm.print_bytes()};
  }

  function pair(pcm, index) {
    const out = new Int16Array(frames * 2);
    for (let i = index * 2, j = 0; j < out.length; i += stride) {
      out[j++] = pcm[i];
      out[j++] = pcm[i + 1];
    }
    return out;
  }

  function wave(samples) {
    const buffer = new ArrayBuffer(44 + samples.byteLength);
    const data = new DataView(buffer);
    const chars = (offset, str) => [...str].forEach((ch,i) => data.setUint8(offset+i, ch.charCodeAt(0)));
    const u32 = (offset, value) => data.setUint32(offset, value, true);
    const u16 = (offset, value) => data.setUint16(offset, value, true);
    chars(0, 'RIFF'); u32(4, buffer.byteLength - 8); chars(8, 'WAVEfmt ');
    u32(16, 16); u16(20, 1); u16(22, 2); u32(24, hz);
    u32(28, hz * 4); u16(32, 4); u16(34, 16);
    chars(36, 'data'); u32(40, samples.byteLength);
    for (let i = 0; i < samples.length; ++i) data.setInt16(44 + 2*i, samples[i], true);
    return new Uint8Array(buffer);
  }
  return {hz, frames, names, stride, fields, engine, bounce, pair, wave};
})();
if (typeof module !== 'undefined') module.exports = Print;
