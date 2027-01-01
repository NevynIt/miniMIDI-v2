// Isolated Web Serial and removable volume doubles. Never touch a real device.
import assert from 'node:assert/strict'
import { requestBoot, writeDrive } from '../../apc-emulator/web/standard/designer/ws34641.js'
const events = []
function receiver(chip = 'rp2350', busy = 0) {
  let rx
  return {
    async open() {},
    async close() {},
    readable: new ReadableStream({
      start(pipe) {
        rx = pipe
      },
    }),
    writable: new WritableStream({
      write(msg) {
        const cmd = new TextDecoder().decode(msg).trim()
        events.push(cmd)
        rx.enqueue(
          new TextEncoder().encode(
            cmd === 'id' ? 'MM2 ' + chip + ' 0123456789abcdef 4d4d0201 1 ' + busy + '\r\n' : 'OK\r\n',
          ),
        )
      },
    }),
  }
}
const bytes = Uint8Array.of(1, 2, 3)
function drive(chip) {
  return {
    async getFileHandle(name) {
      if (name === 'INFO_UF2.TXT')
        return {
          async getFile() {
            return new Blob(['Board-ID: ' + chip])
          },
        }
      assert.equal(name, 'MMRACK.UF2')
      return {
        async createWritable() {
          return {
            async write(data) {
              assert.deepEqual(bytes, data)
              events.push('write')
            },
            async close() {
              events.push('close')
            },
          }
        },
      }
    },
  }
}
globalThis.confirm = () => false
assert.equal(await requestBoot(receiver()), false)
assert.equal(await writeDrive(drive('RP2350'), bytes), false)
globalThis.confirm = () => true
await assert.rejects(requestBoot(receiver('rp2040')), /idle/)
await assert.rejects(requestBoot(receiver('rp2350', 1)), /idle/)
await assert.rejects(writeDrive(drive('RP2040'), bytes), /RP2350/)
assert.equal(await requestBoot(receiver()), true)
assert.equal(await writeDrive(drive('RP2350'), bytes), true)
assert.deepEqual(events, ['id', 'id', 'id', 'id', 'bootsel', 'write', 'close'])
console.log('Idle MM2 restart, drive validation, cancellation and writes passed with software ports')
