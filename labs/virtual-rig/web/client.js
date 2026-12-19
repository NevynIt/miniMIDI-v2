import { clock } from './ports.js'

// All three independent documents use this same module-relative worker URL.
export function connect(role, callbacks) {
  let worker, state, generation
  function post(message) {
    worker?.port.postMessage(message)
  }

  function leave(reason) {
    post({ type: 'bye' })
    worker?.port.close()
    worker = state = generation = null
    callbacks.offline(reason)
  }

  function alive() {
    if (generation) post({ type: 'alive', hidden: document.hidden })
  }

  function join() {
    if (worker) return
    try {
      worker = new SharedWorker(new URL('./router.js', import.meta.url), {
        name: 'miniMIDI.virtual-rig.v1', type: 'module',
      })
    } catch {
      return leave('SharedWorker unavailable. Open these pages on localhost or HTTPS in a supported browser.')
    }
    const current = worker
    worker.onerror = () => {
      if (worker === current) leave('Could not load the shared router')
    }
    worker.port.onmessage = ({ data }) => {
      if (worker !== current) return
      switch (data.type) {
        case 'joined':
          generation = data.gen
          callbacks.history(data.trace)
          break
        case 'state':
          state = data
          callbacks.state(data)
          break
        case 'midi': {
          if (data.gen !== generation || !state || state.paused) break
          const received = clock()
          const reply = callbacks.midi(data)
          post({ type: 'ack', seq: data.seq, epoch: state.epoch, received, hidden: document.hidden, reply })
          break
        }
        case 'ping': return alive()
        case 'trace': return callbacks.trace(data.entry)
        case 'error': return callbacks.error(data.reason)
        case 'offline': return leave(data.reason)
      }
    }
    post({ type: 'join', role, hidden: document.hidden })
  }

  document.addEventListener('visibilitychange', alive)
  window.addEventListener('pagehide', () => leave('Disconnected'))
  window.addEventListener('pageshow', event => { if (event.persisted) join() })

  return {
    join,
    send(events) {
      if (state && !state.paused) post({ type: 'send', epoch: state.epoch, events })
    },
    patch(from, to, enabled) {
      if (state) post({ type: 'edit', revision: state.revision, from, to, enabled })
    },
    panic(paused) {
      if (state) post({ type: 'panic', paused })
    },
  }
}
