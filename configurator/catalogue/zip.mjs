// Small flat ZIP32 subset. Never create files or interpret paths.
export const documentLimit = 256 * 1024
export const archiveLimit = 4 * 1024 * 1024
const countLimit = 256
const local = 0x04034b50, central = 0x02014b50, end = 0x06054b50

function check(ok, reason = 'Invalid or truncated ZIP') {
  if (!ok) throw new Error(reason)
}

function crc32(bytes) {
  let crc = -1
  for (const byte of bytes) {
    crc ^= byte
    for (let bit = 0; bit < 8; bit++)
      crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0)
  }
  return ~crc >>> 0
}

async function inflate(bytes, size) {
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate-raw'))
  const reader = stream.getReader()
  const result = new Uint8Array(size)
  let offset = 0
  try {
    while (true) {
      const {done, value} = await reader.read()
      if (done) break
      check(offset + value.length <= size, 'ZIP expanded beyond declared size')
      result.set(value, offset)
      offset += value.length
    }
    check(offset === size)
    return result
  } finally {
    await reader.cancel().catch(() => {})
  }
}

export async function unpack(bytes, parse) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length)
  const word = i => view.getUint16(i, true)
  const long = i => view.getUint32(i, true)
  const endAt = bytes.length - 22
  check(endAt >= 0 && long(endAt) === end && !word(endAt + 20),
    'Expected a ZIP without an archive comment')
  const count = word(endAt + 10)
  check(count && count <= countLimit, 'Expected 1–256 profiles')
  check(!long(endAt + 4) && word(endAt + 8) === count)
  const directory = long(endAt + 16)
  check(directory + long(endAt + 12) === endAt)
  const names = new Set(), profiles = []
  const decode = new TextDecoder('utf-8', {fatal: true})
  let cursor = directory, total = 0
  for (let i = 0; i < count; i++) {
    check(cursor + 46 <= endAt && long(cursor) === central)
    const flags = word(cursor + 8), method = word(cursor + 10)
    const crc = long(cursor + 16), packed = long(cursor + 20), size = long(cursor + 24)
    const length = word(cursor + 28), at = long(cursor + 42)
    check(!(flags & ~0x80e) && !word(cursor + 34) && [0, 8].includes(method),
      'Use unencrypted stored or deflated ZIP entries')
    total += size
    check(size <= documentLimit && total <= archiveLimit, 'ZIP contents too large')
    check(at + 30 <= directory && long(at) === local && word(at + 6) === flags &&
      word(at + 8) === method && word(at + 26) === length)
    if (!(flags & 8))
      check(long(at + 14) === crc && long(at + 18) === packed && long(at + 22) === size)
    const start = at + 30 + length + word(at + 28)
    check(start + packed <= directory)
    const raw = bytes.subarray(cursor + 46, cursor + 46 + length)
    cursor += 46 + length + word(cursor + 30) + word(cursor + 32)
    check(cursor <= endAt && raw.every((byte, j) => byte === bytes[at + 30 + j]))
    const name = decode.decode(raw)
    check(/^[^./\\:\x00-\x1f][^/\\:\x00-\x1f]*\.ya?ml$/i.test(name) && !names.has(name),
      'Expected unique top-level YAML filenames')
    names.add(name)
    const data = bytes.subarray(start, start + packed)
    const content = method ? await inflate(data, size) : data
    check(content.length === size && crc32(content) === crc, 'ZIP checksum failed for ' + name)
    profiles.push(parse(content, name))
  }
  check(cursor === endAt)
  return profiles
}

// Write stored entries. Central records repeat the local metadata after "made by".
export function pack(profiles, serialize) {
  check(profiles.length && profiles.length <= countLimit, 'Expected 1–256 profiles')
  const body = [], records = []
  let offset = 0, directorySize = 0
  for (const [index, profile] of profiles.entries()) {
    const data = serialize(profile)
    const name = new TextEncoder().encode('profile-' + (index + 1) + '.yaml')
    const header = new DataView(new ArrayBuffer(30))
    header.setUint32(0, local, true)
    header.setUint16(4, 20, true)
    header.setUint16(12, 33, true) // 1980-01-01
    header.setUint32(14, crc32(data), true)
    header.setUint32(18, data.length, true)
    header.setUint32(22, data.length, true)
    header.setUint16(26, name.length, true)
    const record = new DataView(new ArrayBuffer(46))
    record.setUint32(0, central, true)
    record.setUint16(4, 20, true)
    new Uint8Array(record.buffer).set(new Uint8Array(header.buffer, 4), 6)
    record.setUint32(42, offset, true)
    body.push(header, name, data)
    records.push(record, name)
    offset += 30 + name.length + data.length
    directorySize += 46 + name.length
    check(offset + directorySize + 22 <= archiveLimit, 'ZIP too large')
  }
  const footer = new DataView(new ArrayBuffer(22))
  footer.setUint32(0, end, true)
  footer.setUint16(8, profiles.length, true)
  footer.setUint16(10, profiles.length, true)
  footer.setUint32(12, directorySize, true)
  footer.setUint32(16, offset, true)
  return new Blob([...body, ...records, footer], {type: 'application/zip'})
}
