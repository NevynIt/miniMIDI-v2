import http from 'node:http'
import {existsSync, readFileSync} from 'node:fs'
import {createRequire} from 'node:module'
import {pathToFileURL} from 'node:url'
import {Room} from './room.mjs'
import {protocol,roomId} from './web/protocol.mjs'
import {clock,devices} from './web/ports.js'

// The offline Labs image has Playwright's own ws bundle. Standalone installs
// use the ws dependency directly, without shipping a second copy of Playwright.
const require=createRequire(import.meta.url)
function websocket() {
  // The offline archive carries the exact dependency used by the browser tests.
  const bundled='./vendor/playwright-core/utilsBundleImpl.cjs'
  if (existsSync(new URL(bundled,import.meta.url))) return require(bundled).wsServer
  try {return require('ws').WebSocketServer}
  catch (error) {
    if (error.code!=='MODULE_NOT_FOUND') throw error
    const playwright=createRequire(require.resolve('playwright'))
    const core=createRequire(playwright.resolve('playwright-core'))
    return core('./lib/utilsBundle.js').wsServer
  }
}
const WSS=websocket()
export const base='/minimidi/virtual-rig/r11/'
const mime={html:'text/html; charset=utf-8',js:'text/javascript',mjs:'text/javascript',
            css:'text/css',woff2:'font/woff2',wasm:'application/wasm',mmp:'application/octet-stream',txt:'text/plain'}
const app=['index.html','surface.mjs','client.mjs','protocol.mjs','midi.mjs','session.mjs',
           'style.css','Space.woff2','Plex.woff2','apc-key-25.js','ports.js','phrase.js',
           'sequencer.js','studio.mjs','listen.mjs','sound.js','sound.css']
const reference=['index.html','controller.js','sequencer.html','synth.html','synth.js','ports.js',
                 'sequencer.js','router.js','desk.js','client.js','phrase.js','style.css']

export async function listen({port=0, baseline=false, labs=null}={}) {
  const root=labs?'/r11/':base
  const band=existsSync(new URL('./band.mjs',import.meta.url))?await import('./band.mjs'):null
  const rooms=new Map()
  const single=labs?null:new Room()
  if (single) rooms.set('',single)
  function findRoom(id) {
    if (single) return single
    if (typeof id!=='string' || !roomId.test(id)) return
    if (!rooms.has(id)) {
      if (rooms.size>=32) return
      rooms.set(id,new Room())
    }
    const room=rooms.get(id)
    room.emptySince=null
    return room
  }
  const files=new Map()
  function mount(dir,names) {
    for (const name of names) {
      const file={mime:mime[name.split('.').at(-1)],body:readFileSync(new URL(dir+'/'+name,import.meta.url))}
      if (band && name==='index.html' && dir==='web') {
        file.body=Buffer.from(file.body.toString().replace('<div class="network">',
          '<a class="button" style="margin-bottom:14px;color:var(--mint)" href="crossing.html">Play Crossing · two APCs, one song →</a><div class="network">'))
      }
      if (labs && name==='index.html') {
        file.body=Buffer.from(file.body.toString().replace('<html lang="en">','<html lang="en" data-hosted>'))
      }
      const path=root+(dir==='web'?'':'r10/')
      files.set(path+name,file)
      if (name==='index.html') files.set(path,file)
    }
  }
  mount('web',app)
  if(band) mount('web',band.files)
  if (baseline) mount('r10',reference)
  labs?.mount(files,mime)
  let host
  const localHosts=new Set()
  const pathOf=raw=>labs?labs.path(raw):raw
  const allowedHost=value=>localHosts.has(value) ||
    (labs && (value===new URL(labs.external).host || value===new URL(labs.external).host+':443'))
  const httpd=http.createServer((req,res)=>{
    const path=pathOf(req.url.split('?')[0])
    const file=files.get(path)
    if (!allowedHost(req.headers.host) || !['GET','HEAD'].includes(req.method)) return res.writeHead(403).end()
    if (labs && (path==='/r11'||path==='/three'||path==='/r21'||path==='/r48'||path==='/r89'||path==='/r108'||path==='/r116'||path==='/r145'||path==='/r164'||path==='/r191'||path==='/r199'||path==='/r214'||path==='/r270'||path==='/r274'||path==='/r240'||path==='/r282'||path==='/r268'||path==='/r258'||path==='/r283'))
      return res.writeHead(302,{Location:path.slice(1)+'/'+req.url.slice(req.url.split('?')[0].length)}).end()
    if (!labs && path==='/') return res.writeHead(302,{Location:base}).end()
    if (!labs && path==='/minimidi') return res.writeHead(200,{'Content-Type':'text/plain'}).end(
      'miniMIDI Labs index is outside this offline runner. Use Back to return.')
    if (!file) return res.writeHead(404).end()
    const headers={'Content-Type':file.mime,'Cache-Control':'no-store','Content-Length':file.body.length,
      'X-Content-Type-Options':'nosniff','Referrer-Policy':'no-referrer',
      'Permissions-Policy':'microphone=(), camera=(), midi=(), usb=(), serial=(), hid=()'}
    if (labs && (path.startsWith('/r191/')||path.startsWith('/r199/'))) {
      headers['Permissions-Policy']='microphone=(), camera=(), midi=(self), usb=(), serial=(), hid=()'
      headers['Content-Security-Policy']="default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; connect-src 'self'; style-src 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'"
    }
    if (labs && path==='/r199/patch.html')
      headers['Content-Security-Policy']=headers['Content-Security-Policy'].replace("script-src 'self'", "script-src 'self' 'unsafe-inline'")
    if (labs && path==='/r145/Join.html')
      headers['Content-Disposition']='attachment; filename="R110-Join.html"'
    if (labs && path.startsWith('/r116/')) {
      // Only this standalone page can ask for the two native musical links.
      headers['Permissions-Policy']='microphone=(), camera=(), midi=(self), usb=(), serial=(self), hid=()'
      headers['Content-Security-Policy']="frame-ancestors 'none'"
      if (path.endsWith('/STAGE.HTM')) headers['Content-Disposition']='attachment; filename="STAGE.HTM"'
    }
    // Preserve the workbench's WASM and worker policies. The room uses only
    // local modules and a same-origin WebSocket via the authenticated proxy.
    if (path.startsWith(root)) {
      const local=localHosts.has(req.headers.host)?'ws://'+req.headers.host:''
      const crossing=path===root+'crossing.html'
      const wasm=crossing?" 'wasm-unsafe-eval'":""
      const assets=crossing?"'self' ":""
      const secure=labs?labs.external.replace('https:','wss:'):''
      headers['Content-Security-Policy']="default-src 'none'; script-src 'self'"+wasm+"; worker-src 'self'; style-src 'self' 'unsafe-inline'; font-src 'self'; img-src data:; connect-src "+assets+local+" "+secure+"; frame-ancestors 'none'; base-uri 'none'"
    }
    res.writeHead(200,headers)
    res.end(file.body)
  })
  const wss=new WSS({noServer:true,perMessageDeflate:false,maxPayload:24576})
  httpd.on('upgrade',(req,socket,head)=>{
    const {host:target,origin}=req.headers
    const trusted=(localHosts.has(target) && origin==='http://'+target) ||
                  (labs && origin===labs.external && allowedHost(target))
    if (req.method!=='GET' || pathOf(req.url)!==root+'midi' || !trusted ||
        req.headers['sec-websocket-protocol']!==protocol || wss.clients.size>=(labs?128:12)) {
      socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\nContent-Length: 0\r\n\r\n')
      return
    }
    wss.handleUpgrade(req,socket,head,ws=>{
      let room, peer, retired=false, windowStart=performance.now(), cost=0
      const end=()=>ws.close()
      const timeout=setTimeout(()=>{if(!peer) ws.terminate()},labs?10000:3000)
      function leave() {
        clearTimeout(timeout)
        if (!retired && peer) room.retire(peer,'closed')
        retired=true
      }
      function write(obj) {
        if (ws.readyState!==1) return
        if (ws.bufferedAmount>262144) { ws.terminate(); return }
        ws.send(JSON.stringify(obj))
        // Fan out the final note once, in parallel with the visual synth.
        // Listeners need no extra trip through the synth or its LED reply.
        if (obj.type==='midi' && obj.to==='voices') {
          const {via,gen,epoch,bytes}=obj
          for (const p of room.peers) if (p.role==='controller')
            p.write({type:'play',via,gen,epoch,bytes})
        }
      }
      ws.on('close',leave)
      ws.on('error',()=>{ws.terminate();leave()})
      ws.on('message',(data,binary)=>{
        if (retired || ws.readyState!==1) return
        let msg
        try { if(!binary) msg=JSON.parse(data.toString()) }
        catch {return ws.close(1007)}
        if (!msg || typeof msg!=='object' || Array.isArray(msg)) return ws.close(1008)
        if (labs || room?.engine) {
          if (performance.now()-windowStart>1000) {windowStart=performance.now(); cost=0}
          cost+=Math.max(1,Array.isArray(msg.events)?msg.events.length:0)
          if (cost>1024) return ws.close(1008)
          if (labs && !room?.engine && msg.type==='sync' && Object.keys(msg).length===1) return write({type:'clock',time:clock()})
        }
        if (peer) return room.handle(peer,msg)
        if (band && msg.type==='crossing' && Object.keys(msg).length===3 && ['A','B'].includes(msg.role)) {
          room=band.findBand(rooms,msg.room)
          peer=room?.join(msg.role,write,end)
        } else if (msg.type==='join' && Object.keys(msg).length===(labs?3:2) &&
            typeof msg.role==='string' && Object.hasOwn(devices,msg.role)) {
          room=findRoom(msg.room)
          peer=room?.join(msg.role,write,end)
        }
        if (!peer) {
          write({type:'offline',reason:room?'Role already in use':'Room unavailable'})
          ws.close(1008)
        } else clearTimeout(timeout)
      })
    })
  })
  await new Promise((resolve,reject)=>{
    httpd.once('error',reject)
    httpd.listen(port,labs?.bind??'127.0.0.1',resolve)
  })
  host='127.0.0.1:'+httpd.address().port
  for (const name of labs?.local??['127.0.0.1']) localHosts.add(name+':'+httpd.address().port)
  const pulse=setInterval(()=>{
    for (const [id,room] of rooms) {
      room.pulse()
      if (room!==single && !room.peers.size) {
        room.emptySince??=performance.now()
        if (performance.now()-room.emptySince>=60000) {
          room.stop()
          rooms.delete(id)
        }
      }
    }
  },2000)
  return {room:single,rooms,url:'http://'+host+root,
    async stop(){
      clearInterval(pulse)
      for (const room of rooms.values()) room.stop()
      rooms.clear()
      for (const client of wss.clients) client.terminate()
      wss.close()
      await new Promise(resolve=>{httpd.close(resolve);httpd.closeAllConnections()})
    }}
}

if (process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href) {
  const runtime=await listen({port:Number(process.argv[2]||0)})
  console.log('Session      '+runtime.url+'\nSurface      '+runtime.url+'?surface\nLoopback only. Ctrl+C closes the room.')
  const shutdown=()=>runtime.stop()
  process.once('SIGINT',shutdown)
  process.once('SIGTERM',shutdown)
}
