// Each copy comes straight from the original PCM window. A symmetric
// Blackman-windowed sinc centred on the original timeline has no added delay.
const phases = 512;
function kernels(stride) {
  const scale = Math.max(1, stride),
    radius = Math.ceil(36 * scale),
    table = [];
  if (radius > 1024) throw Error("Rate change too large for the local filter");
  const phase = (p) => {
    if (table[p]) return table[p];
    const weights = new Float64Array(2 * radius + 1);
    let sum = 0;
    for (let i = -radius; i <= radius; i++) {
      const delta = i - p / phases;
      const a = (Math.PI * delta) / radius,
        b = (Math.PI * 0.94 * delta) / scale;
      const w =
        Math.abs(delta) > radius
          ? 0
          : 0.42 + 0.5 * Math.cos(a) + 0.08 * Math.cos(2 * a);
      sum += weights[i + radius] = w * (b ? Math.sin(b) / b : 1);
    }
    for (let i = 0; i < weights.length; i++) weights[i] /= sum;
    return (table[p] = weights);
  };
  return { radius, phase };
}

export const frameSize = (z) => (z.channels * z.bits) / 8;
const bytes = (z) => z.frames * frameSize(z);
export function wavSize(z) {
  const n = bytes(z);
  return 44 + n + (n & 1);
}
export function wav(z) {
  const out = new Uint8Array(wavSize(z)),
    view = new DataView(out.buffer);
  const tag = (i, s) => out.set(new TextEncoder().encode(s), i);
  const u = (i, x) => view.setUint16(i, x, true),
    l = (i, x) => view.setUint32(i, x, true);
  tag(0, "RIFF");
  l(4, out.length - 8);
  tag(8, "WAVEfmt ");
  l(16, 16);
  u(20, 1);
  u(22, z.channels);
  l(24, z.rate);
  l(28, z.rate * frameSize(z));
  u(32, frameSize(z));
  u(34, z.bits);
  tag(36, "data");
  l(40, bytes(z));
  return out;
}

function readPCM(view, at, bits) {
  return bits === 16
    ? view.getInt16(at, true) / 32768
    : (view.getInt16(at + 1, true) * 256 + view.getUint8(at)) / 8388608;
}

// The callback gives only the requested bytes, including the filter halo.
// Keep the two loop edges available separately, even for very long sustains.
export function convert(read, src, dst, stride) {
  const out = wav(dst),
    data = new DataView(out.buffer);
  const { radius, phase } = kernels(stride);
  const width = frameSize(src),
    unit = src.bits / 8;
  const block = (first, end) => {
    const b = read(src.path, src.offset + first * width, (end - first) * width);
    if (b.length !== (end - first) * width)
      throw Error("Incomplete local PCM read");
    return new DataView(b.buffer, b.byteOffset, b.byteLength);
  };
  const raw =
    stride === 1 && src.channels === dst.channels && src.bits === dst.bits;
  const halo = radius + Math.ceil(stride) + 2;
  const start =
    src.loop && !raw
      ? block(src.begin, Math.min(src.end, src.begin + halo))
      : null;
  const tailAt = Math.max(src.begin, src.end - halo);
  const tail = src.loop && !raw ? block(tailAt, src.end) : null;
  let clipped = 0;
  const step = Math.max(1, Math.floor(8192 / Math.max(1, stride)));
  for (let j = 0; j < dst.frames; j += step) {
    const limit = Math.min(dst.frames, j + step);
    if (raw) {
      out.set(
        read(src.path, src.offset + j * width, (limit - j) * width),
        44 + j * width,
      );
      continue;
    }
    const first = Math.max(0, Math.floor(j * stride) - halo);
    const page = block(
      first,
      Math.min(src.frames, Math.ceil(limit * stride) + halo),
    );
    for (let i = j; i < limit; i++) {
      const loop = src.loop && i >= dst.begin && i < dst.end;
      const pos = loop
        ? src.begin +
          ((i - dst.begin) * (src.end - src.begin)) / (dst.end - dst.begin)
        : i * stride;
      const centre = Math.floor(pos);
      const weights =
        stride === 1 ? [1] : phase(Math.round((pos - centre) * phases));
      let left = 0,
        right = 0;
      for (let k = 0; k < weights.length; k++) {
        let ix = centre + k - (stride === 1 ? 0 : radius),
          view = page,
          base = first;
        if (loop && (ix < src.begin || ix >= src.end)) {
          const len = src.end - src.begin;
          ix = src.begin + ((((ix - src.begin) % len) + len) % len);
          if (ix >= tailAt) {
            view = tail;
            base = tailAt;
          } else {
            view = start;
            base = src.begin;
          }
        }
        if (ix < 0 || ix >= src.frames) continue;
        const at = (ix - base) * width;
        left += weights[k] * readPCM(view, at, src.bits);
        if (src.channels === 2)
          right += weights[k] * readPCM(view, at + unit, src.bits);
      }
      if (src.channels === 2 && dst.channels === 1) left = (left + right) * 0.5;
      for (let c = 0; c < dst.channels; c++) {
        const at = 44 + ((i * dst.channels + c) * dst.bits) / 8,
          full = 2 ** (dst.bits - 1);
        let x = Math.round((c ? right : left) * full);
        if (x >= full || x < -full) {
          clipped++;
          x = Math.max(-full, Math.min(full - 1, x));
        }
        if (dst.bits === 16) data.setInt16(at, x, true);
        else {
          data.setUint8(at, x);
          data.setInt16(at + 1, x >> 8, true);
        }
      }
    }
  }
  return { out, clipped };
}
