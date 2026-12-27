// Recompute from the trusted bundle. Never execute data from the download.
import {readFileSync,statSync} from 'node:fs'
import {prepare} from './build/provider.mjs'
const path=process.argv[2]
if(statSync(path).size>65536)throw Error('Plan exceeds 64 KiB')
const text=readFileSync(path,'utf8')
const expected=prepare(JSON.parse(text).edit)
if(JSON.stringify(expected,null,2)+'\n'!==text)throw Error('Not a canonical replay')
console.log('PASS',expected.allocation.id,expected.rows.map(r=>r.sink).join(''),expected.image236.sha256)
