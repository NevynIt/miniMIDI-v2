// Foreground setup and lookahead are separate from the 32-frame mixer.
export function check(ok, msg = "invalid sample or event") {
  if (!ok) throw Error(msg);
}
export function frames(h, size) {
  const v = new DataView(h.buffer, h.byteOffset, h.byteLength);
  check(h.length >= 44 && size >= 46 && size % 2 === 0 && size <= 9436844);
  const text = new TextDecoder();
  check(
    text.decode(h.subarray(0, 4)) === "RIFF" &&
      text.decode(h.subarray(8, 16)) === "WAVEfmt " &&
      text.decode(h.subarray(36, 40)) === "data",
  );
  check(
    [size - 8, 16, 65537, 48000, 96000, 1048578, size - 44].every(
      (n, i) => v.getUint32([4, 16, 20, 24, 28, 32, 40][i], true) === n,
    ),
  );
  return (size - 44) / 2;
}
export function wav(pcm) {
  const bytes = new Uint8Array(44 + pcm.length * 2),
    v = new DataView(bytes.buffer);
  bytes.set(
    new TextEncoder().encode("RIFF    WAVEfmt                 " + "    data"),
  );
  for (const [i, n] of [
    [4, bytes.length - 8],
    [16, 16],
    [20, 65537],
    [24, 48000],
    [28, 96000],
    [32, 1048578],
    [40, pcm.length * 2],
  ])
    v.setUint32(i, n, true);
  for (let i = 0; i < pcm.length; i++) v.setInt16(44 + 2 * i, pcm[i], true);
  return bytes;
}
function voice(e, bank) {
  const {
    at = 0,
    slot,
    flip = 255,
    pitch = 0,
    start = 0,
    slices = 1,
    slice = 0,
    reverse = false,
    loop = false,
    choke = 0,
    attack = 0,
    release = 0,
    filter = 1,
    drive = 0,
    velocity = 127,
  } = e;
  const id = flip === 255 ? slot : flip,
    source = bank.get(id);
  check(source, "missing slot " + id);
  const width = Math.floor(source.n / slices),
    length = e.length ?? width - start,
    speed = 2 ** (pitch / 12);
  const gate = e.gate ?? Math.ceil(length / speed);
  check(
    [
      at,
      slot,
      flip,
      slices,
      slice,
      start,
      length,
      gate,
      attack,
      release,
      choke,
      velocity,
    ].every((x) => Number.isSafeInteger(x) && x >= 0),
  );
  check(
    slot < 128 &&
      (flip < 128 || flip === 255) &&
      slices >= 1 &&
      slices <= 128 &&
      slice < slices &&
      length > 0 &&
      start + length <= width &&
      gate > 0 &&
      gate <= 4718400 &&
      attack <= gate &&
      release <= gate &&
      velocity <= 127,
  );
  check(
    [pitch, filter, drive].every(Number.isFinite) &&
      Math.abs(pitch) <= 36 &&
      filter > 0 &&
      filter <= 1 &&
      drive >= 0 &&
      drive <= 20 &&
      typeof reverse === "boolean" &&
      typeof loop === "boolean",
  );
  return {
    at,
    source,
    lo: slice * width + start,
    length,
    speed,
    gate,
    reverse,
    loop,
    choke,
    attack,
    release,
    filter,
    drive,
    gain: velocity / 127,
    pos: 0,
    y: 0,
    buf: new Float64Array(32),
  };
}
function gather(v, base, n) {
  const b = v.buf;
  b.fill(0);
  for (let i = Math.max(0, v.at - base); i < n; i++) {
    const age = base + i - v.at;
    if (age >= v.gate || (!v.loop && v.pos >= v.length)) {
      v.done = true;
      break;
    }
    const j = Math.floor(v.pos),
      frac = v.pos - j,
      k = j + 1 < v.length ? j + 1 : v.loop ? 0 : j;
    const a = v.source.get(v.lo + (v.reverse ? v.length - 1 - j : j)),
      z = v.source.get(v.lo + (v.reverse ? v.length - 1 - k : k));
    b[i] =
      (a + (z - a) * frac) *
      v.gain *
      Math.min(
        1,
        (age + 1) / (v.attack || 1),
        (v.gate - age) / (v.release || 1),
      );
    v.pos += v.speed;
    if (v.loop) v.pos %= v.length;
  }
}
// No file access or per-frame objects. Inputs are already staged.
export function mix32(active, out, n) {
  for (let i = 0; i < n; i++) {
    let sum = 0;
    for (let j = 0; j < active.length; j++) {
      const v = active[j];
      if (i < v.begin || i >= v.end) continue;
      v.y += v.filter * (v.buf[i] - v.y);
      sum += v.drive ? Math.tanh((v.drive * v.y) / 32768) * 32767 : v.y;
    }
    out[i] = Math.max(-32768, Math.min(32767, Math.round(sum)));
  }
}
export function render(bank, events, n) {
  check(
    Number.isInteger(n) &&
      n > 0 &&
      n <= 4718400 &&
      events.length > 0 &&
      events.length <= 4096,
  );
  const list = events.map((e) => voice(e, bank)).sort((a, b) => a.at - b.at);
  const record = new Int16Array(n),
    out = new Int16Array(32);
  let active = [],
    idx = 0,
    tail = 0;
  for (const v of list) {
    check(v.at < n);
    tail = Math.max(
      tail,
      v.at +
        (v.loop ? v.gate : Math.min(v.gate, Math.ceil(v.length / v.speed))),
    );
  }
  for (let base = 0; base < n; base += 32) {
    const count = Math.min(n - base, 32);
    active = active.filter(
      (v) => !v.done && base - v.at < v.gate && (v.loop || v.pos < v.length),
    );
    for (const v of active) {
      v.begin = 0;
      v.end = count;
    }
    while (idx < list.length && list[idx].at < base + count) {
      const v = list[idx++];
      v.begin = v.at - base;
      v.end = count;
      if (v.choke)
        for (const u of active)
          if (u.choke === v.choke) {
            u.end = v.begin;
            u.done = true;
          }
      check(active.length < 16, "more than 16 voices touching a block");
      active.push(v);
    }
    for (const v of active) {
      gather(v, base, v.end);
      if (v.done && !v.loop)
        v.end = Math.min(v.end, v.at + Math.ceil(v.length / v.speed) - base);
      v.end = Math.min(v.end, v.at + v.gate - base);
    }
    mix32(active, out, count);
    record.set(out.subarray(0, count), base);
  }
  return { record, tail };
}
