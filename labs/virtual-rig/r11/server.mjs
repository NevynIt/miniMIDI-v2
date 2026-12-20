import http from 'node:http'
import {existsSync, readFileSync} from 'node:fs'
import {createRequire} from 'node:module'
import {pathToFileURL} from 'node:url'
import {Room} from './room.mjs'
import {protocol} from './web/protocol.mjs'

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
            css:'text/css',woff2:'font/woff2'}
const app=['index.html','surface.mjs','client.mjs','protocol.mjs','midi.mjs','session.mjs',
           'style.css','Space.woff2','Plex.woff2','apc-key-25.js','ports.js','phrase.js',
           'sequencer.js','studio.mjs']
const reference=['index.html','controller.js','sequencer.html','synth.html','synth.js','ports.js',
                 'sequencer.js','router.js','desk.js','client.js','phrase.js','style.css']

export async function listen({port=0, baseline=false}={}) {
  const room=new Room()
  const files=new Map()
  function mount(dir,names) {
    for (const name of names) {
      const file={mime:mime[name.split('.').at(-1)],body:readFileSync(new URL(dir+'/'+name,import.meta.url))}
      const path=base+(dir==='web'?'':'r10/')
      files.set(path+name,file)
      if (name==='index.html') files.set(path,file)
    }
  }
  mount('web',app)
  if (baseline) mount('r10',reference)
  let host
  const httpd=http.createServer((req,res)=>{
    const path=req.url.split('?')[0]
    const file=files.get(path)
    if (req.headers.host!==host || req.method!=='GET') return res.writeHead(403).end()
    if (path==='/') return res.writeHead(302,{Location:base}).end()
    if (path==='/minimidi') return res.writeHead(200,{'Content-Type':'text/plain'}).end(
      'miniMIDI Labs index is outside this offline runner. Use Back to return.')
    if (!file) return res.writeHead(404).end()
    res.writeHead(200,{'Content-Type':file.mime,'Cache-Control':'no-store',
      'X-Content-Type-Options':'nosniff','Permissions-Policy':'microphone=(), camera=(), midi=(), usb=(), serial=(), hid=()',
      'Content-Security-Policy':"default-src 'none'; script-src 'self'; worker-src 'self'; style-src 'self' 'unsafe-inline'; font-src 'self'; img-src data:; connect-src ws://"+host+"; frame-ancestors 'none'; base-uri 'none'"})
    res.end(file.body)
  })
  const wss=new WSS({noServer:true,perMessageDeflate:false,maxPayload:24576})
  httpd.on('upgrade',(req,socket,head)=>{
    if (req.method!=='GET' || req.url!==base+'midi' || req.headers.host!==host ||
        req.headers.origin!=='http://'+host || req.headers['sec-websocket-protocol']!==protocol ||
        wss.clients.size>=12) {
      socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\nContent-Length: 0\r\n\r\n')
      return
    }
    wss.handleUpgrade(req,socket,head,ws=>{
      let peer, retired=false
      const end=()=>ws.close()
      const timeout=setTimeout(()=>{if(!peer) ws.terminate()},3000)
      function leave() {
        clearTimeout(timeout)
        if (!retired && peer) room.retire(peer,'closed')
        retired=true
      }
      function write(obj) {
        if (ws.readyState!==1) return
        if (ws.bufferedAmount>262144) { ws.terminate(); return }
        ws.send(JSON.stringify(obj))
      }
      ws.on('close',leave)
      ws.on('error',()=>{ws.terminate();leave()})
      ws.on('message',(data,binary)=>{
        if (retired || ws.readyState!==1) return
        let msg
        try { if(!binary) msg=JSON.parse(data.toString()) }
        catch {return ws.close(1007)}
        if (!msg || typeof msg!=='object' || Array.isArray(msg)) return ws.close(1008)
        if (peer) return room.handle(peer,msg)
        if (msg.type==='join' && Object.keys(msg).length===2)
          peer=room.join(msg.role,write,end)
        if (!peer) {
          write({type:'offline',reason:'Unknown role or already in use'})
          ws.close(1008)
        } else clearTimeout(timeout)
      })
    })
  })
  await new Promise((resolve,reject)=>{
    httpd.once('error',reject)
    httpd.listen(port,'127.0.0.1',resolve)
  })
  host='127.0.0.1:'+httpd.address().port
  const pulse=setInterval(()=>room.pulse(),2000)
  return {room,url:'http://'+host+base,
    async stop(){
      clearInterval(pulse)
      room.stop()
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
