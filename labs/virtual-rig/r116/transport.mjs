import {MusicClient,instruments} from '../build/r116/input/labs/lua-runtime/r118/client.mjs'
import {Contacts,feedback} from './midi.mjs'

const delay = ms => new Promise(resolve=>setTimeout(resolve,ms))
const operations = /^M1[HIGTRF](?:[A-F0-9]{2}){4,34}\n$/
export const parameters = ['tone','volume','pan','x','y']

// Device transport. One LF-delimited musical exchange at a time. Never
// reinterpret a missing, partial or malformed reply as a successful edit.
export async function connectControls(api=navigator.serial,timeout=1400) {
  if (!api?.requestPort) throw Error('Web Serial is unavailable on this page.')
  // R105's native stereo descriptor. Explicit user choice remains required.
  const port = await api.requestPort({filters:[{usbVendorId:0xcafe,usbProductId:0x4052}]})
  await port.open({baudRate:115200})
  let reader,writer,closed=false,busy=false
  async function close() {
    if (closed) return
    closed=true
    await Promise.allSettled([reader?.cancel(),writer?.abort()])
    reader?.releaseLock()
    writer?.releaseLock()
    await port.close().catch(()=>{})
  }
  try {
    reader=port.readable.getReader()
    writer=port.writable.getWriter()
  } catch (e) { await close(); throw e }
  async function transfer(line) {
    await writer.write(new TextEncoder().encode(line))
    let answer=''
    for (;;) {
      const {value,done}=await reader.read()
      if (done || closed) throw Error('Alpha disconnected.')
      for (const byte of value) {
        if (byte===13) continue
        if (byte===10) {
          if (answer.startsWith('M1')) return answer+'\n'
          answer='' // ignore bounded startup banners, never display their contents
        } else {
          if (byte<32 || byte>126 || answer.length>=154) throw Error('Malformed Alpha reply.')
          answer+=String.fromCharCode(byte)
        }
      }
    }
  }
  async function exchange(line) {
    if (closed || busy || !operations.test(line)) throw Error('Musical link unavailable.')
    let timer
    busy=true
    try {
      return await Promise.race([transfer(line),new Promise((_,reject)=>{
        timer=setTimeout(()=>reject(Error('No musical reply. Reconnect and read the strip.')),timeout)
      })])
    } catch (e) {
      void close()
      throw e
    } finally { clearTimeout(timer); busy=false }
  }
  return {exchange,close}
}

// Independent of document, timers, Web MIDI and Web Serial. One owner per
// WASM instance, with an explicit 48-frame clock and replaceable PC lease.
export class Fixture {
  constructor(module,remote=true) {
    this.module=module
    this.remote=remote
    module._init(Number(remote))
    this.apc=new Contacts((port,bytes)=>module._edge(port?1:2,...bytes)===1)
  }
  read() {
    const [page,focus,bank,playing,panic,showing,frames,hits,master,bpm,step,drops,
      keys,pc,keyPedal,pcPedal,keyRoute,pcRoute,graph,room,pending,peak,wet,block,
      completed,conflicts,rejected,recording,queued,samples]=
      Array.from({length:30},(_,i)=>this.module._state(i)>>>0)
    return {page,focus,bank,playing,panic,showing,frames,hits,master,bpm,step,drops,
      keys,pc,keyPedal,pcPedal,keyRoute,pcRoute,graph,room,pending,peak,wet,block,
      completed,conflicts,rejected,recording,queued,samples}
  }
  render(blocks) {
    if (!Number.isInteger(blocks) || blocks<1 || blocks>64) throw RangeError('1–64 blocks')
    const start=this.module._render(blocks)>>>1
    return this.module.HEAP16.subarray(start,start+96*blocks)
  }
  attach({lag=0}={}) {
    const m=this.module
    if (this.link) throw Error('PC port already assigned.')
    const id=m._join()
    const active=()=>this.link===link && id===m._session()
    const contacts=new Contacts((port,bytes)=>active() && m._edge(port,...bytes)===1)
    const link=this.link={
      id,contacts,
      exchange:async line=>{
        if (!operations.test(line)) throw Error('Musical command required.')
        if (lag) await delay(lag)
        if (!active()) throw Error('Retired session.')
        const reply=m.ccall('post','string',['string'],[line])
        if (lag) await delay(lag)
        if (!active()) throw Error('Retired session.')
        return reply
      },
      lamps:()=>{
        if (!active()) return []
        return Array.from({length:55},(_,i)=>{
          const n=m._lamp(i)
          const packet=[n>>>16,(n>>>8)&255,n&255]
          if (!feedback(packet)) throw Error('Invalid lamp reply.')
          return packet
        })
      },
      close:()=>{
        if (!active()) return
        contacts.release()
        this.link=null
        m._retire()
      }
    }
    return link
  }
}

// Serialise all traffic, including polling. Capture the user's observed
// revision outside this queue. Never replay a write after conflict or loss.
export class Inspector {
  constructor(link) {
    this.open=true
    this.queue=Promise.resolve()
    this.client=new MusicClient(async line=>{
      if (!this.open) throw Error('Link closed.')
      const t=performance.now()
      const reply=await link.exchange(line)
      if (!this.open) throw Error('Link closed.')
      this.rtt=performance.now()-t
      return reply
    })
  }
  close() { this.open=false }
  run(fn) {
    const job=this.queue.then(fn)
    this.queue=job.catch(()=>{})
    return job
  }
  async snapshot() {
    const client=this.client
    const head=await client.hello()
    if (!head.session || !head.boot || head.tracks!==8 || head.length!==32)
      throw Error('Incompatible Alpha session.')
    if (this.data && (head.boot!==this.data.head.boot || head.session!==this.data.head.session))
      throw Error('Alpha session changed. Reconnect for fresh state.')
    const graph=await client.graph()
    if (graph.boots[0]!==head.boot) throw Error('Graph generation changed.')
    let strips=this.data?.strips
    if (!strips || head.revision!==this.data.head.revision) {
      strips=[]
      for (let i=0;i<instruments.length;i++) {
        const strip=await client.read(i)
        // Do not publish a mixture of two revisions. Refresh on the next poll.
        if (strip.revision!==head.revision) return null
        strips.push(strip)
      }
    }
    return this.data={head,graph,strips,rtt:this.rtt}
  }
  poll() { return this.run(()=>this.snapshot()) }
  set(track,field,value,base) {
    return this.run(async()=>{
      if (!parameters.includes(field)) throw Error('Unknown control.')
      let status
      try { ({status}=await this.client.set(track,field,value,base)) }
      catch (e) {
        if (!['stale','conflict','busy','panic'].includes(e.message)) throw e
        status=e.message
      }
      const data=await this.snapshot()
      return {status,data}
    })
  }
  place(room,graph,lead=400) {
    return this.run(async()=>{
      const head=await this.client.hello()
      if (head.boot!==this.data.head.boot || head.session!==this.data.head.session)
        throw Error('Session changed before placement.')
      let status
      const when=head.block+lead
      try { ({status}=await this.client.place(room,graph,when)) }
      catch (e) {
        if (!['unavailable','stale','busy','panic','late','cpu','ram','refused'].includes(e.message)) throw e
        status=e.message
      }
      return {status,when,data:await this.snapshot()}
    })
  }
}
