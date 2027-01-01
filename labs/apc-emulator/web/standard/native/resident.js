// Configuration mode replaces the direct-call group as one unit (ADR 0029).
// Reuse the native command framing, chunk offsets and CRC.
import { Connection } from './protocol.js'
export class Resident extends Connection {
  async identify() {
    const reply = await this.ask('id', 3000)
    const board = /^MMHW2 (rp2040-pizero|rp2040-usb) (idle|rack)$/.exec(reply)
    if (board) return { profile: board[1], mode: board[2] }
    if (/^MMHW1 /.test(reply)) return { mode: 'previous' }
    return super.identify(reply)
  }
  async ok(cmd) {
    await super.ok(cmd)
    if (cmd.startsWith('rack ')) {
      for (let i = 0; i < 80; i++) {
        if ((await this.ask('ready')) === 'OK') return
        await new Promise((resolve) => setTimeout(resolve, 20))
      }
      throw Error('The previous rack did not stop.')
    }
  }
}
// Read the mount order from the exact image sent to the board.
function missingSamples(record, status) {
  if (!/^MEDIA [0-9a-f]$/.test(status) || record.length < 32) return status
  const mask = parseInt(status.slice(-1), 16)
  const view = new DataView(record.buffer, record.byteOffset, record.byteLength)
  let pos = 32 + view.getUint32(8, true) + view.getUint32(12, true)
  const decoder = new TextDecoder()
  if (decoder.decode(record.slice(pos, pos + 4)) !== 'MMS1') return status
  const count = record[pos + 4],
    missing = []
  pos += 5
  for (let i = 0; i < count; i++) {
    const len = record[pos + 3]
    if (mask & (1 << i)) missing.push(decoder.decode(record.slice(pos + 4, pos + 4 + len)))
    pos += 4 + len
  }
  return missing.join(', ') || status
}
export async function sendRack(port, profile, record, progress) {
  if (!(record instanceof Uint8Array) || !record.length)
    throw Error('Build the performance rack first.')
  const link = new Resident(port)
  const who = await link.open()
  try {
    if (!who.profile) throw Error('Install the resident loader from Goals first.')
    if (who.profile !== profile)
      throw Error('This rack targets ' + profile + '. Connected to ' + who.profile + '.')
    if (
      !confirm(
        'Stop the current rack and run this trusted build in RAM on ' +
          profile +
          '? Power cycling restores the startup image.',
      )
    )
      return false
    await link.upload('rack ' + record.length.toString(16), record, progress)
    const after = await link.identify()
    if (after.profile !== profile || after.mode !== 'rack')
      throw Error('The board did not accept the rack.')
    if (profile === 'rp2040-pizero') {
      const status = await link.ask('media')
      if (status !== 'MEDIA 0')
        throw Error(
          'Rack loaded. Some samples are unavailable (' +
            missingSamples(record, status) +
            '). Check SD paths, PCM format and sample memory.',
        )
    }
    return true
  } finally {
    await link.close().catch(() => {})
  }
}
