// Construct reduced reply lines from a new WASM run. Peripheral and fault
// fields are synthetic constants, never measurements from a live board.
import assert from 'node:assert/strict'
import Travel from '../build/r145/travel.js'
import {Device,note,encoder} from './player.mjs'
import {Client} from './client.mjs'
import {review} from './review.mjs'

const d=new Device(await Travel()), c=new Client(message=>assert.fail(message))
const join=()=>c.join({name:'Sim',device:d,write:(p,b)=>d.write(p,b)})
const samples={}
function snapshot(stage){
  d.advance(250)
  const s=d.state()
  samples[stage]=[
    `PANEL master=${s.published} conflict=${s.conflicts} drops=${s.drops} stale=0`,
    `BAND library=0 page=${s.page} flash=1 usb=0 playing=${s.playing} show=${s.show} held=${s.gates} reject=0 epoch=1 romhits=${s.flash}`,
    `PCM ms=${s.ms} notes=${s.notes} pads=${s.pads} pc=${s.pc} nz=${s.nz}`,
    `UI panic=${s.panic}`,'ISO mode=0 alt=0 mute=1 rx=0']
}
join()
snapshot('ready')
c.phrase(0)
for(let t=0;t<3200;t++){c.advance(t); d.advance(1)}
snapshot('phrase')
c.send(1,encoder(1))
snapshot('up')
c.send(1,encoder(-1))
snapshot('down')
c.chord()
snapshot('held')
c.leave()
snapshot('left')
d.toggleBand()
snapshot('band')
join()
snapshot('joined')
c.chord()
snapshot('chord')
c.leave()
snapshot('closed')
join()
snapshot('rejoined')
c.send(0,note(65,92))
d.advance(120)
c.send(0,note(65,0))
snapshot('fresh')
assert.match(review(samples),/12 snapshots/)
for(const [stage,row,key] of [['phrase',2,'pads'],['left',1,'held'],['closed',2,'pc'],
    ['rejoined',2,'notes'],['band',1,'playing'],['fresh',4,'alt'],['up',0,'master']]){
  const broken=structuredClone(samples)
  broken[stage][row]=broken[stage][row].replace(new RegExp(key+'=[0-9]+'),key+'=999')
  assert.throws(()=>review(broken),new RegExp(stage))
}
assert.throws(()=>review({...samples,closed:undefined}),/closed/)
if(process.argv.includes('--example'))
  console.log(JSON.stringify({_source:'R145 simulated example only',...samples},null,2))
else console.log('Saved reply checker · WASM sequence and eight negative tests passed')
