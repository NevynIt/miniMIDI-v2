import { connect } from '../rig/client.js'
import { clock } from '../rig/ports.js'

export const room = new URLSearchParams(location.hash.slice(1)).get('room')
export function cable(id, host, receive, status) {
  if (!/^[a-f0-9]{32}$/.test(id)) throw Error('Open the controller from the wizard.')
  let online = false,
    generation
  function state(connected, message) {
    online = connected
    status(connected, message)
  }
  const link = connect(
    host ? 'synth' : 'controller',
    {
      history() {},
      trace() {},
      midi({ bytes, cable }) {
        receive(bytes, cable)
      },
      state(s) {
        const peer = s.online[host ? 'controller' : 'synth']
        if (peer?.gen !== generation && online) state(false, 'Disconnected')
        generation = peer?.gen
        const next = !!peer && !s.paused
        if (next !== online) state(next, next ? 'Connected' : 'Disconnected')
      },
      error: (message) => status(online, message),
      offline: (message) => state(false, message),
    },
    id,
  )
  link.join()
  return {
    send(bytes, cable = 0, ms = 0) {
      if (online) link.send([{ bytes, cable, due: clock() + Math.max(0, ms) }])
    },
    close: link.close,
    cancel() {
      link.panic(true)
      link.panic(false)
    },
  }
}
