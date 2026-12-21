import {execFileSync} from 'node:child_process'
import {fileURLToPath} from 'node:url'
import {crc32} from 'node:zlib'
import assert from 'node:assert/strict'
import {cases, stride, stop, end, render, records, hex, divergence} from './trace.mjs'

const dir = new URL('../build/r108/',import.meta.url)
function native(name,pass,width) {
  const raw = execFileSync(fileURLToPath(new URL(name,dir)),[pass,width],{maxBuffer:10e6})
  const t = 8 + raw.readUInt32LE(0) * stride, a = t + raw.readUInt32LE(4)
  assert.equal(raw.length,a + end * 6)
  return {blocks:raw.subarray(8,t),trace:raw.subarray(t,a),
    stereo:raw.subarray(a,a + end * 4),mono:raw.subarray(a + end * 4)}
}

const engines = {}
for (const name of ['stock','sessions']) engines[name] = await (await import(new URL(name+'.js',dir))).default()
for (const [pass,scenario] of cases.entries()) {
  const baseline = {}
  for (const width of [48,64]) {
    const versions = {}
    for (const [name,engine] of Object.entries(engines)) {
      const ref = versions[name] = native(name,pass,width)
      const web = render(engine,pass,width)
      const mismatch = divergence(ref,web)
      assert.equal(mismatch,null,JSON.stringify({name,scenario,width,mismatch}))
      const events = take => records(take).filter(row => ['N','G','W'].includes(row[0]))
      if (width === 48) baseline[name] = ref
      else {
        for (const key of ['mono','stereo']) assert.ok(ref[key].equals(baseline[name][key]),scenario+' '+key)
        assert.deepEqual(events(ref),events(baseline[name]))
      }
      console.log([name,scenario,width,'match',hex(crc32(ref.mono.subarray(0,stop*2))),
        events(ref).filter(e=>e[0]==='N').length].join(','))
    }
    const change = divergence(versions.stock,versions.sessions)
    if (scenario === 'panic') {
      assert.deepEqual(change,{frame:672096,field:'scheduled',expected:4,actual:0})
      assert.ok(versions.stock.stereo.equals(versions.sessions.stereo))
      console.error('Panic',width,change,records(versions.stock).filter(e=>e[0]==='N' && e[1]>=672096))
    } else assert.equal(change,null,JSON.stringify(change))
  }
}
