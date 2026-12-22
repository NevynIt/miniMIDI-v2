// Saved, redacted operator observations only. No browser, device or service I/O.
import {readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import assert from 'node:assert/strict'

// stage, change in PC events, note-ons and panel presses, stopped gates.
// The separate operator's ordinary Play is the only uncontrolled interval.
const plan=[
  ['ready',null,0,0,0],['phrase',24,4,8,0],['up',1,0,0,0],['down',1,0,0,0],
  ['held',7,3,0,3],['left',1,0,0,0],['band',null],['joined',0,0,0],
  ['chord',7,3,0],['closed',1,0,0],['rejoined',0,0,0],['fresh',2,1,0]
]
function read(lines,stage){
  assert.ok(Array.isArray(lines),stage+' needs saved reply lines')
  const rows=new Map()
  for(const line of lines){
    const [tag,...items]=line.trim().split(/\s+/)
    assert.ok(['PANEL','BAND','UI','ISO','PCM'].includes(tag)&&!rows.has(tag),stage+' unexpected or repeated reply')
    const row=new Map()
    for(const entry of items){
      const [k,v]=entry.split('=')
      assert.ok(!row.has(k),stage+' repeated '+k)
      row.set(k,v)
    }
    rows.set(tag,row)
  }
  return field=>{
    const [tag,key]=field.split('.'),v=rows.get(tag)?.get(key)
    assert.ok(/^\d+$/.test(v)&&Number.isSafeInteger(Number(v)),stage+' missing or malformed '+field)
    return Number(v)
  }
}
export function review(samples){
  let previous,first,playing=0
  for(const [stage,pc,notes,pads,gates] of plan){
    const value=read(samples[stage],stage)
    first??=value
    if(stage==='band')playing=1
    function check(field,n){assert.equal(value(field),n,stage+' '+field)}
    check('BAND.playing',playing)
    check('BAND.flash',1)
    check('PANEL.master',stage==='up'?86:83)
    check('ISO.mute',1)
    for(const field of ['BAND.library','BAND.page','BAND.usb','BAND.show','UI.panic',
                        'ISO.mode','ISO.alt','ISO.rx'])check(field,0)
    for(const field of ['BAND.epoch','BAND.reject','PANEL.conflict','PANEL.drops','PANEL.stale'])
      check(field,first(field))
    if(gates!==undefined)check('BAND.held',gates)
    if(previous){
      assert.ok(value('PCM.ms')-previous('PCM.ms')>=32,stage+' stale clock')
      for(const field of ['PCM.pc','PCM.notes','PCM.pads','PCM.nz','BAND.romhits'])
        assert.ok(value(field)>=previous(field),stage+' reset '+field)
      if(pc!==null){
        check('PCM.pc',previous('PCM.pc')+pc)
        check('PCM.notes',previous('PCM.notes')+notes)
        check('PCM.pads',previous('PCM.pads')+pads)
      }
      if(stage==='phrase')assert.ok(value('BAND.romhits')>previous('BAND.romhits'),'no flash hits')
      if(['phrase','held','band','closed','fresh'].includes(stage))
        assert.ok(value('PCM.nz')>previous('PCM.nz'),stage+' no digital signal')
    }
    previous=value
  }
  return '12 snapshots consistent with aggregate traffic, stopped gates, K8 and PCM. Running key ownership and clock phase remain unverified.'
}
if(process.argv[1] && pathToFileURL(process.argv[1]).href===import.meta.url){
  if(process.argv.length!==3)throw Error('Use node r145/review.mjs saved.json')
  console.log(review(JSON.parse(readFileSync(process.argv[2],'utf8'))))
}
