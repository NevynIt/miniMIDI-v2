// Local ZIP32 directory. Never extract paths or decompress unselected members.
export class PackError extends Error {}
function requireZip(ok, message = "Damaged or unsupported ZIP directory.") {
  if (!ok) throw new PackError(message);
}
const table = Uint32Array.from({ length: 256 }, (_, x) => {
  for (let i = 0; i < 8; i++) x = (x >>> 1) ^ (x & 1 ? 0xedb88320 : 0);
  return x;
});
function crc32(bytes) {
  let c = -1;
  for (const b of bytes) c = (c >>> 8) ^ table[(c ^ b) & 255];
  return ~c >>> 0;
}
function view(buffer) {
  const d = new DataView(buffer);
  return { u: (i) => d.getUint16(i, true), v: (i) => d.getUint32(i, true) };
}
const text = new TextDecoder("utf-8", { fatal: true });
export async function samples(zip) {
  requireZip(zip.size <= 256 * 1024 * 1024, "ZIP exceeds 256 MiB.");
  const base = Math.max(0, zip.size - 65557),
    tail = await zip.slice(base).arrayBuffer();
  const { u, v } = view(tail);
  let end = tail.byteLength - 22;
  while (
    end >= 0 &&
    (v(end) !== 0x06054b50 || end + 22 + u(end + 20) !== tail.byteLength)
  )
    end--;
  requireZip(
    end >= 0,
    "ZIP end missing. Choose an intact Tracks or Rhythm ZIP.",
  );
  const count = u(end + 10),
    size = v(end + 12),
    start = v(end + 16);
  requireZip(
    !v(end + 4) && u(end + 8) === count && start + size === base + end,
  );
  requireZip(
    count <= 8192 && size <= 8388608,
    "ZIP exceeds 8192 entries or 8 MiB directory.",
  );
  const dir = await zip.slice(start, start + size).arrayBuffer(),
    d = view(dir);
  const files = [],
    seen = new Set();
  let pos = 0;
  for (let i = 0; i < count; i++) {
    requireZip(pos + 46 <= size && d.v(pos) === 0x02014b50 && !d.u(pos + 34));
    const len = d.u(pos + 28),
      next = pos + 46 + len + d.u(pos + 30) + d.u(pos + 32);
    requireZip(next <= size && len <= 4096);
    const path = text.decode(new Uint8Array(dir, pos + 46, len));
    const flags = d.u(pos + 8),
      method = d.u(pos + 10),
      crc = d.v(pos + 16),
      packed = d.v(pos + 20),
      n = d.v(pos + 24),
      at = d.v(pos + 42);
    pos = next;
    if (
      /(^|\/)__MACOSX\//i.test(path) ||
      !/(^|\/)PCM\/\d{2,3}_.+\.wav$/i.test(path)
    )
      continue;
    requireZip(
      !path.startsWith("/") &&
        !/[\\\x00-\x1f]/.test(path) &&
        !path.split("/").some((x) => !x || x === ".." || x === "."),
    );
    const key = path.normalize().toLowerCase();
    requireZip(
      !seen.has(key),
      "Duplicate PCM path. Choose an unambiguous Pack.",
    );
    seen.add(key);
    files.push({
      name: path.split("/").pop(),
      webkitRelativePath: path,
      size: n,
      async arrayBuffer() {
        requireZip(
          !(flags & ~0x80e) && (method === 0 || method === 8),
          "Encrypted or unsupported ZIP compression.",
        );
        requireZip(
          n <= 9436844 &&
            packed <= 10 * 1024 * 1024 &&
            at + 30 + packed <= start,
        );
        const h = view(await zip.slice(at, at + 30).arrayBuffer());
        requireZip(
          h.v(0) === 0x04034b50 &&
            h.u(6) === flags &&
            h.u(8) === method &&
            h.u(26) === len,
        );
        const offset = at + 30 + len + h.u(28);
        requireZip(
          offset + packed <= start &&
            text.decode(
              await zip.slice(at + 30, at + 30 + len).arrayBuffer(),
            ) === path,
        );
        const data = zip.slice(offset, offset + packed);
        let out;
        if (!method) out = new Uint8Array(await data.arrayBuffer());
        else {
          let stream;
          try {
            stream = new DecompressionStream("deflate-raw");
          } catch {
            throw new PackError(
              "This browser cannot inflate ZIPs. Use Pack folder.",
            );
          }
          const reader = data.stream().pipeThrough(stream).getReader();
          out = new Uint8Array(n);
          let written = 0;
          try {
            while (true) {
              const { done, value } = await reader.read();
              if (done) break;
              requireZip(
                written + value.length <= n,
                "WAV expands beyond its ZIP size.",
              );
              out.set(value, written);
              written += value.length;
            }
            requireZip(written === n);
          } finally {
            await reader.cancel().catch(() => {});
          }
        }
        requireZip(
          out.length === n && crc32(out) === crc,
          "WAV failed ZIP integrity check.",
        );
        return out.buffer;
      },
    });
  }
  requireZip(pos === size);
  requireZip(files.length, "No numbered WAVs found under PCM in this ZIP.");
  return files;
}
