import {boards,resources} from './compiler.mjs'
const integer=(minimum,maximum)=>({type:'integer',minimum,maximum})
const object=(properties,required=Object.keys(properties))=>({type:'object',properties,required,additionalProperties:false})
const board={oneOf:Object.entries(boards).map(([model,cap])=>object({
 model:{const:model},...Object.fromEntries(resources.map(k=>[k,integer(+(k==='sram'),cap[k])]))
}))}
const needs=object(Object.fromEntries(resources.map(k=>[k,integer(1,boards.RP2350[k])])),[])
const entry=object({id:{type:'string',pattern:'^[A-Za-z][A-Za-z0-9_]{0,31}$'},kind:{enum:['PB','RR','Callable']},needs})
const performance=object({rate:integer(1,4294967295),frames:{const:32},entries:{type:'array',minItems:1,maxItems:64,items:entry}})
console.log(JSON.stringify({$schema:'https://json-schema.org/draft/2020-12/schema',...object({schema:{const:1},board,performance})},null,2))
