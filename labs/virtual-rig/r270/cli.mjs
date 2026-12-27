import fs from 'node:fs'
import {assess} from './admission.mjs'
const inputs=JSON.parse(fs.readFileSync(new URL('inputs.json',import.meta.url)))
const profile=JSON.parse(fs.readFileSync(process.argv[2]||0))
const report=assess(inputs,profile)
console.log(JSON.stringify(report,null,2))
if(!report.accepted)process.exitCode=1
