import { clock } from './ports.js'

// All three independent documents use this same module-relative worker URL.
export function connect(role, callbacks, room = '') {
  const listeners = new AbortController()
  const { signal } = listeners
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
      const name = 'miniMIDI.virtual-rig.v1' + (room ? ':' + room : '')
      const url = new URL('./router.js', import.meta.url)
      worker = room && !globalThis.SharedWorker
        ? privateWorker(url, name, role)
        : new SharedWorker(url, {name, type: 'module'})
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

  document.addEventListener('visibilitychange', alive, {signal})
  window.addEventListener('pagehide', () => leave('Disconnected'), {signal})
  window.addEventListener('pageshow', event => { if (event.persisted) join() }, {signal})

  return {
    join,
    close() { listeners.abort(); leave('Disconnected') },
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

// A browser without SharedWorker can still run the same router for a
// single pair. The synth owns its worker and the other tab joins by name.
function privateWorker(url, name, role) {
  if (role === 'synth') {
    const worker = new Worker(url, {name, type: 'module'})
    const { port1, port2 } = new MessageChannel()
    worker.postMessage(null, [port2])
    worker.port = port1
    const close = port1.close.bind(port1)
    port1.close = () => {
      close()
      worker.terminate()
      const notify = new BroadcastChannel(name)
      notify.postMessage({type:'offline',reason:'Disconnected'})
      notify.close()
    }
    return worker
  }
  const port = new BroadcastChannel(name)
  // The host may still be loading the worker when the controller opens.
  const send = port.postMessage.bind(port)
  let retry, timeout
  port.postMessage = data => {
    send(data)
    if(data.type==='join') retry=setInterval(()=>send(data),500)
  }
  function watch() {
    clearTimeout(timeout)
    timeout=setTimeout(()=>port.onmessage?.({data:{type:'offline',reason:'Router unavailable'}}),10000)
  }
  watch()
  port.addEventListener('message',()=>{clearInterval(retry);watch()})
  const close=port.close.bind(port)
  port.close=()=>{clearInterval(retry);clearTimeout(timeout);close()}
  return {port}
}
