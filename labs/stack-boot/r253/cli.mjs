import {readFileSync} from 'node:fs'
import {allocate} from './allocator.mjs'
try{
 const nodes=JSON.parse(readFileSync(process.argv[2]??0,'utf8'))
 console.log(JSON.stringify(allocate(nodes),null,2))
}catch(e){console.error(e.message);process.exitCode=1}
