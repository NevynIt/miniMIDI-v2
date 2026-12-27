const u={type:'integer',minimum:0,maximum:4294967295}
const pos={...u,minimum:1}
const object=properties=>({type:'object',properties,required:Object.keys(properties),additionalProperties:false})
const bounds=keys=>object(Object.fromEntries(keys.split(' ').map(k=>[k,u])))
const job=(calls,memory)=>object({self:pos,memory,calls:object(calls)})
const bus={...pos,maximum:32},sram={const:'sram'}
const schema=object({
 format:{const:'miniMIDI.TIME/1'},mode:{const:'synthetic'},
 node:{enum:['Alpha','Delta']},image:{type:'string',pattern:'^[a-f0-9]{64}$'},
 frames:{const:32},rate:{const:48000},hz:pos,events:{...u,maximum:4},
 cores:{type:'array',minItems:2,maxItems:2,items:bounds('pb rr service irq contention dispatch margin')},
 jobs:object({bus:job({},sram),panel:job({bus},{enum:['sram','bounded']}),voice:job({bus},sram)}),
 service:bounds('deferrals waitFrames jitterFrames leadFrames')
})
console.log(JSON.stringify({$schema:'https://json-schema.org/draft/2020-12/schema',...schema},null,2))
