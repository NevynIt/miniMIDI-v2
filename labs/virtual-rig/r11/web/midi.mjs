import {gesture, isReturn} from './protocol.mjs'

// A caller supplies an already authorized MIDIAccess and explicit port IDs.
// No enumeration by display name, automatic permission request or SysEx.
// Port objects can change without a change of ID. Old callbacks are fenced.
export function bindWebMIDI(access, ids, hooks) {
  let binding, stopped=false
  function retire() {
    if (!binding) return
    const old=binding
    binding=null
    old.key.removeEventListener('midimessage',old.keyEvent)
    old.panel.removeEventListener('midimessage',old.panelEvent)
    if (old.ready) hooks.detach()
    for (const port of [old.key,old.panel,old.out]) {
      if (port.state==='connected') port.close().catch(()=>{})
    }
  }
  async function discover() {
    if (stopped) return
    const key=access.inputs.get(ids.key), panel=access.inputs.get(ids.panel)
    const out=access.outputs.get(ids.out)
    if (key===panel || [key,panel,out].some(port=>port?.state!=='connected')) {
      retire()
      return
    }
    if (binding?.key===key && binding.panel===panel && binding.out===out) return
    retire()
    const active=binding={key,panel,out}
    function receive(onPanel) {
      return event=>{
        if (!active.ready || active!==binding) return
        const msg=Array.from(event.data)
        if (isReturn(msg)) return hooks.reflection?.(msg)
        const bytes=gesture(onPanel,msg)
        if (!bytes) return
        const when=event.timeStamp ?? performance.now()
        hooks.input({due:performance.timeOrigin+when,bytes})
      }
    }
    active.keyEvent=receive(false)
    active.panelEvent=receive(true)
    try {
      await Promise.all([key.open(),panel.open(),out.open()])
      if (binding!==active) return
      key.addEventListener('midimessage',active.keyEvent)
      panel.addEventListener('midimessage',active.panelEvent)
      active.ready=true
      hooks.attach()
    } catch (e) {
      if (active===binding) {
        retire()
        hooks.error('MIDI ports could not open')
      }
    }
  }
  access.addEventListener('statechange',discover)
  discover()
  return {
    write(bytes) {
      if (!binding?.ready || !isReturn(bytes)) return false
      try {
        binding.out.send(bytes)
        return true
      } catch {
        retire()
        hooks.error('MIDI feedback unavailable')
        return false
      }
    },
    close() {
      stopped=true
      access.removeEventListener('statechange',discover)
      retire()
    }
  }
}

// Test double for the MIDIAccess, MIDIInput and MIDIOutput interfaces used
// above. All hardware-facing calls end at the local R09 web component.
class Port extends EventTarget {
  constructor(id,type) {
    super()
    this.id=id
    this.type=type
    this.state='connected'
    this.connection='closed'
  }
  async open() { this.connection='open'; return this }
  async close() { this.connection='closed'; return this }
  inject(bytes) {
    if (this.connection!=='open' || this.state!=='connected') return
    const msg=new Event('midimessage')
    msg.data=new Uint8Array(bytes)
    this.dispatchEvent(msg)
  }
}
export function virtualAPC(apc, level) {
  const ids={key:'apc-keybed',panel:'apc-panel',out:'apc-feedback'}
  const access=new EventTarget()
  access.inputs=new Map()
  access.outputs=new Map()
  let reflect=false
  function input(panel,bytes) {
    access.inputs.get(panel?ids.panel:ids.key)?.inject(bytes)
  }
  apc.addEventListener('midioutput',({detail})=>input(detail.cable===1,detail.bytes))
  function plug(online) {
    if (!online) {
      for (const port of [...access.inputs.values(),...access.outputs.values()]) port.state='disconnected'
      access.inputs.clear()
      access.outputs.clear()
      apc.clearLeds()
      apc.releaseAll()
    } else {
      access.inputs.set(ids.key,new Port(ids.key,'input'))
      access.inputs.set(ids.panel,new Port(ids.panel,'input'))
      const out=new Port(ids.out,'output')
      out.send=bytes=>{
        if (out.connection!=='open' || out.state!=='connected') throw Error('Output gone')
        if (bytes[0]===0xbf) level(bytes[2])
        else apc.receive(apc.ports.feedback,bytes)
        if (reflect) input(true,bytes)
      }
      access.outputs.set(ids.out,out)
    }
    access.dispatchEvent(new Event('statechange'))
  }
  plug(true)
  return {access,ids,plug,input,reflect(enabled){ reflect=enabled }}
}
