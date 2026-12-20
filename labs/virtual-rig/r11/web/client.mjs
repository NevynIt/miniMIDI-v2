import {clock} from './ports.js'
import {protocol} from './protocol.mjs'

// A musical endpoint per socket, including its acknowledgement path. No
// pending application writes survive a reconnect, even with the same role.
export function connect(role, hooks) {
  let socket, timer, watchdog, gen, state, wanted=false, failures=0, id=0
  function send(msg) {
    if (socket?.readyState!==WebSocket.OPEN) return
    if (socket.bufferedAmount>131072) return socket.close()
    socket.send(JSON.stringify(msg))
  }
  function forget(reason) {
    clearTimeout(watchdog)
    const previous=socket
    socket=state=gen=null
    previous?.close()
    hooks.offline(reason)
  }
  function watch() {
    clearTimeout(watchdog)
    watchdog=setTimeout(()=>socket?.close(),11000)
  }
  function join() {
    wanted=true
    clearTimeout(timer)
    if (socket) return
    const path=new URL('midi',location.href)
    path.protocol=location.protocol==='https:'?'wss:':'ws:'
    const ws=socket=new WebSocket(path,protocol)
    watch()
    ws.onopen=()=>{if(ws===socket) send({type:'join',role})}
    ws.onclose=()=>{
      if (socket!==ws) return
      forget('Reconnecting')
      if (wanted) timer=setTimeout(join,Math.min(3000,250*2**failures++))
    }
    ws.onmessage=({data})=>{
      if (socket!==ws) return
      const m=JSON.parse(data)
      switch(m.type) {
        case 'joined':
          gen=m.gen
          failures=0
          hooks.joined?.(gen,m.trace)
          break
        case 'state':
          state=m
          hooks.state(m,gen)
          break
        case 'midi': {
          if (!state || gen!==m.gen || m.epoch!==state.epoch || state.paused) return
          const received=clock()
          const reply=hooks.midi(m) ?? null
          if (ws===socket) send({type:'ack',epoch:state.epoch,seq:m.seq,received,reply})
          break
        }
        case 'ping': watch(); send({type:'alive'}); break
        case 'trace': hooks.trace?.(m.entry); break
        case 'error': hooks.error(m.reason); break
        case 'offline':
          wanted=false
          forget(m.reason)
          hooks.rejected?.()
          break
      }
    }
  }
  function leave() {
    wanted=false
    clearTimeout(timer)
    send({type:'bye'})
    forget('Disconnected')
  }
  return {
    join,leave,
    send(events) {
      if (!state || state.paused) return
      send({type:'send',epoch:state.epoch,id:++id,events})
    },
    patch(cable,enabled) {if(state) send({type:'edit',revision:state.revision,cable,enabled})},
    delay(ms) {if(state) send({type:'delay',ms})},
    panic() {if(state) send({type:'panic',paused:!state.paused})}
  }
}
