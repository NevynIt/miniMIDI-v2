// Startup for the existing Labs port. The standalone runner stays on loopback.
import {readFileSync,existsSync} from 'node:fs'
import {networkInterfaces} from 'node:os'
import {pathToFileURL} from 'node:url'
import {listen} from './server.mjs'

const assets=[
  'index.html','apc.html','mixer.html','patchbay.html','sequencer.html','synth.html',
  'apc-controls.js','apc-key-25.js','art.js','audio.js','controller.js','model.js',
  'recorder.js','rig-client.js','rig.css','rig.js','session.js','views.js','wiring.js',
  'lib/audio.wasm','lib/bank.js','lib/engine.js','lib/score.css','lib/score.js',
  'lib/fonts/Plex.woff2','lib/fonts/Plex-LICENSE.txt','lib/fonts/Space.woff2','lib/fonts/Space-LICENSE.txt',
  'surfaces/bridge.js','surfaces/controller.js','surfaces/labels.js','surfaces/markings.js','surfaces/pages.js',
  'three/sound.css','three/sound.js',
  'three/index.html','three/controller.js','three/sequencer.html','three/synth.html',
  'three/synth.js','three/ports.js','three/sequencer.js','three/router.js','three/desk.js',
  'three/client.js','three/phrase.js','three/style.css'
]
export const external='https://ai.dweomyr.it'
const prefix='/minimidi/virtual-rig'
export async function serveLabs({port=8106,bind='0.0.0.0',origin=external}={}) {
  const local=['localhost','127.0.0.1',...Object.values(networkInterfaces()).flat()
                .filter(i=>i.family==='IPv4').map(i=>i.address)]
  return listen({port,labs:{
    bind,external:origin,local,
    // Caddy strips the lab prefix. Also accept the full path in a direct preview.
    path(raw) { return raw.startsWith(prefix+'/')?raw.slice(prefix.length):raw },
    mount(files,mime) {
      // Snapshot only the published browser files before taking the port.
      for (const [round,name] of [['r21','Stack.html'],['r48','Rehearsal.html'],['r89','Patch-views.html'],['r108','Replay.html'],['r116','STAGE.HTM'],['r145','Join.html'],['r164','Crossing.html']]) {
        const page={mime:mime.html,body:readFileSync(new URL('../'+round+'/'+name,import.meta.url))}
        files.set('/'+round+'/',page)
        files.set('/'+round+'/index.html',page)
        if (round==='r145') files.set('/r145/Join.html',page)
        if (round==='r116') files.set('/r116/STAGE.HTM',page)
        if (round==='r21') files.set('/Stack.html',page)
      }
      const packetLab=new URL('../r268/index.html',import.meta.url)
      if (existsSync(packetLab)) {
        const file={mime:mime.html,body:readFileSync(packetLab)}
        files.set('/r268/',file)
        files.set('/r268/index.html',file)
      }
      const sessionViews=new URL('../r258/index.html',import.meta.url)
      if (existsSync(sessionViews)) {
        const file={mime:mime.html,body:readFileSync(sessionViews)}
        files.set('/r258/',file)
        files.set('/r258/index.html',file)
      }
      const recovery=new URL('../r283/index.html',import.meta.url)
      if (existsSync(recovery)) {
        const file={mime:mime.html,body:readFileSync(recovery)}
        files.set('/r283/',file)
        files.set('/r283/index.html',file)
      }
      const slice=new URL('../r282/index.html',import.meta.url)
      if (existsSync(slice)) {
        const file={mime:mime.html,body:readFileSync(slice)}
        files.set('/r282/',file)
        files.set('/r282/index.html',file)
      }
      const actions=new URL('../r240/index.html',import.meta.url)
      if (existsSync(actions)) {
        const file={mime:mime.html,body:readFileSync(actions)}
        files.set('/r240/',file)
        files.set('/r240/index.html',file)
      }
      const pulse=new URL('../r274/index.html',import.meta.url)
      if (existsSync(pulse)) {
        const file={mime:mime.html,body:readFileSync(pulse)}
        files.set('/r274/',file)
        files.set('/r274/index.html',file)
      }
      const admission=new URL('../r270/index.html',import.meta.url)
      if (existsSync(admission)) {
        const file={mime:mime.html,body:readFileSync(admission)}
        files.set('/r270/',file)
        files.set('/r270/index.html',file)
      }
      const timing=new URL('../r214/index.html',import.meta.url)
      if (existsSync(timing)) {
        const file={mime:mime.html,body:readFileSync(timing)}
        files.set('/r214/',file)
        files.set('/r214/index.html',file)
      }
      const desk=new URL('../r199/',import.meta.url)
      if (existsSync(desk)) {
        for (const name of ['index.html','patch.html','app.js','sound.js','player.wasm','proof.json','fflate.js','notices.txt','fflate.txt','gallery.json']) {
          const file={mime:name.endsWith('.json')?'application/json':mime[name.split('.').at(-1)],body:readFileSync(new URL(name,desk))}
          files.set('/r199/'+name,file)
          if (name==='index.html') files.set('/r199/',file)
        }
      }
      const circuit=new URL('../r191/',import.meta.url)
      if (existsSync(circuit)) {
        for (const name of ['index.html','app.js','sound.js','player.wasm','proof.json','fflate.js','notices.txt','fflate.txt']) {
          const file={mime:name==='proof.json'?'application/json':mime[name.split('.').at(-1)],body:readFileSync(new URL(name,circuit))}
          files.set('/r191/'+name,file)
          if (name==='index.html') files.set('/r191/',file)
        }
      }
      for (const name of assets) {
        let body=readFileSync(new URL('../../web/'+name,import.meta.url))
        if (name==='index.html' && existsSync(packetLab))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r268/">Packet lab</a></nav>'))
        if (name==='index.html' && existsSync(sessionViews))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r258/">Session views</a></nav>'))
        if (name==='index.html' && existsSync(recovery))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r283/">Recovery</a></nav>'))
        if (name==='index.html' && existsSync(slice))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r282/">Performance</a></nav>'))
        if (name==='index.html' && existsSync(actions))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r240/">Shared controls</a></nav>'))
        if (name==='index.html' && existsSync(pulse))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r274/">Pulse</a></nav>'))
        if (name==='index.html' && existsSync(admission))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r270/">Admission</a></nav>'))
        if (name==='index.html' && existsSync(timing))
          body=Buffer.from(body.toString().replace('</nav>','<a href="r214/">Core timing</a></nav>'))
        if (name==='index.html' && existsSync(circuit))
          body=Buffer.from(body.toString().replace('</nav>',existsSync(desk)?'<a href="r199/">Circuit</a></nav>':'<a href="r191/">Circuit</a></nav>'))
        if (name==='index.html')
          body=Buffer.from(body.toString().replace('data-page="home"','data-page="home" data-midi-room'))
        if (name==='index.html' || name==='patchbay.html')
          body=Buffer.from(body.toString().replace('<body ','<body data-patch-views '))
        const file={mime:mime[name.split('.').at(-1)],body}
        files.set('/'+name,file)
        if (name.endsWith('index.html')) files.set('/'+name.slice(0,-10),file)
      }
    }
  }})
}

if (process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href) {
  const runtime=await serveLabs()
  console.log('Virtual Rig and MIDI room listening on 8106 under '+external+prefix+'/')
  const shutdown=()=>runtime.stop()
  process.once('SIGINT',shutdown)
  process.once('SIGTERM',shutdown)
}
