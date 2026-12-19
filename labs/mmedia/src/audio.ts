// Convert the first ten seconds of uncompressed big-endian AIFF to browser PCM.
export async function preview(f: File) {
  const b = new DataView(await f.slice(0, 8 * 1024 * 1024).arrayBuffer());
  const tag = (i: number) =>
    String.fromCharCode(...new Uint8Array(b.buffer, i, 4));
  if (tag(0) !== "FORM" || tag(8) !== "AIFF") throw Error("Expected AIFF");
  let channels = 0,
    rate = 0,
    width = 0;
  for (let i = 12; i + 8 <= b.byteLength;) {
    const n = b.getUint32(i + 4),
      start = i + 8;
    if (tag(i) === "COMM") {
      channels = b.getUint16(start);
      width = b.getUint16(start + 6) / 8;
      rate = Math.round(
        b.getUint32(start + 10) * 2 ** (b.getUint16(start + 8) - 16383 - 31),
      );
    }
    if (
      tag(i) === "SSND" &&
      [1, 2].includes(channels) &&
      [1, 2, 3, 4].includes(width) &&
      rate >= 8000 &&
      rate <= 192000
    ) {
      const pos = start + 8 + b.getUint32(start),
        stride = channels * width;
      const count =
        Math.floor(
          Math.min(start + n - pos, b.byteLength - pos, rate * 10 * stride) /
            stride,
        ) * stride;
      if (count <= 0) throw Error("Empty AIFF");
      const a = new Uint8Array(count + 44),
        v = new DataView(a.buffer);
      a.set(new TextEncoder().encode("RIFF    WAVEfmt "));
      a.set([100, 97, 116, 97], 36);
      for (const [i, x] of [
        [4, count + 36],
        [16, 16],
        [24, rate],
        [28, rate * stride],
        [40, count],
      ])
        v.setUint32(i, x, true);
      for (const [i, x] of [
        [20, 1],
        [22, channels],
        [32, stride],
        [34, width * 8],
      ])
        v.setUint16(i, x, true);
      for (let j = 0; j < count; j += width)
        for (let k = 0; k < width; k++)
          a[44 + j + k] =
            b.getUint8(pos + j + width - 1 - k) ^ (width === 1 ? 128 : 0);
      return new Blob([a], { type: "audio/wav" });
    }
    i = start + n + (n % 2);
  }
  throw Error("Unsupported AIFF");
}
