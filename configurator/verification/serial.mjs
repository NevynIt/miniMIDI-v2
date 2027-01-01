import { validateReply } from './model.mjs'

const delay = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
// Match the exact pair accepted by diagnostics/main.c before driving either board.
const wiredR9 = { A: 'A1257247063E2178', C: '50447350C057631C' }
const labels = { A: 'Alpha', C: 'Charlie' }

// The browser owns the selected ports only for the duration of a check. No
// hardware-control service, persisted port handle or background polling.
async function session(port, role, run) {
  await port.open({ baudRate: 115200 })
  let reader, writer
  try {
    await port.setSignals({ dataTerminalReady: true })
    reader = port.readable.getReader()
    writer = port.writable.getWriter()
    const name = labels[role]
    async function readLine() {
      let line = ''
      const decoder = new TextDecoder()
      while (line.length < 512) {
        const { value, done } = await reader.read()
        if (done) throw Error(name + ' disconnected.')
        line += decoder.decode(value, { stream: true })
        if (line.length <= 512 && line.includes('\n')) {
          try {
            return JSON.parse(line)
          } catch {
            break
          }
        }
      }
      throw Error(
        name +
          ' did not reply in the expected format. Check the RAM diagnostic.',
      )
    }
    async function ask(cmd) {
      let timer
      const request = async () => {
        await writer.write(new TextEncoder().encode(cmd + '\n'))
        return validateReply(await readLine(), cmd)
      }
      try {
        return await Promise.race([
          request(),
          new Promise((_, reject) => {
            timer = setTimeout(
              () => reject(Error(name + ' did not reply in time.')),
              3500,
            )
          }),
        ])
      } finally {
        clearTimeout(timer)
      }
    }
    const identity = await ask('id')
    if (
      !identity.ok ||
      identity.board !== role ||
      identity.build !== 'H28' ||
      identity.uid !== wiredR9[role]
    )
      throw Error('This port is not running the ' + name + ' diagnostic.')
    return await run(ask, identity)
  } finally {
    if (reader) {
      await reader.cancel().catch(() => {})
      reader.releaseLock()
    }
    if (writer) {
      await writer.abort().catch(() => {})
      writer.releaseLock()
    }
    await port.close()
  }
}

export async function identify(serial, role) {
  const port = await serial.requestPort({
    filters: [
      { usbVendorId: 0x2e8a, usbProductId: role === 'A' ? 0x0009 : 0x000a },
    ],
  })
  const uid = await session(port, role, (_, id) => id.uid)
  return { port, uid }
}

export async function measure(ports, test, current) {
  if (!['oled', 'tdm'].includes(test))
    throw Error('No automatic check for this connection.')
  function guard(role, id) {
    if (!current() || ports[role]?.uid !== id.uid)
      throw Error('The board or design changed. Check the connections again.')
  }
  return session(ports.A.port, 'A', async (a, idA) => {
    guard('A', idA)
    const at = new Date().toISOString()
    if (test === 'oled') return { test, at, alpha: await a('oled') }
    return session(ports.C.port, 'C', async (c, idC) => {
      guard('A', idA)
      guard('C', idC)
      // Charlie waits on inputs before Alpha generates the frame clock.
      const [rx, tx] = await Promise.allSettled([
        c('tdm'),
        delay(100).then(() => {
          guard('A', idA)
          return a('tdm')
        }),
      ])
      for (const response of [rx, tx])
        if (response.status === 'rejected') throw response.reason
      return { test, at, alpha: tx.value, charlie: rx.value }
    })
  })
}
