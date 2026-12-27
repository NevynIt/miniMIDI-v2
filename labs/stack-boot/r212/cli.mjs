import {readFileSync} from 'node:fs'
import {compile} from './compiler.mjs'
try{process.stdout.write(compile(readFileSync(process.argv[2]??0,'utf8')))}
catch(e){console.error(e.message);process.exitCode=1}
