// Bundle these pure producer modules with build.mjs for both Node and browser.
export function prepare(edit){
 const {target,route,pb,rr,pin}=edit
 if(![0,1].includes(route)||![0,1].includes(target))throw Error('Unknown target or sink')
 const declaration=structuredClone(fixtures.nodes[target])
 declaration.providers.panel.fixed.gpio[0]=pin
 const board=JSON.parse(compile(JSON.stringify(declaration.profile)))
 const allocation=allocate([declaration]).nodes[0]
 const {image}=allocation
 const timing=structuredClone(fixtures.profile)
 timing.node=allocation.id
 timing.image=image.sha256
 timing.cores[0].rr=rr
 timing.cores[1].pb=pb
 const decision=assess(fixtures.inputs,timing)
 if(!decision.accepted)throw Error(decision.error)
 const artifact=fixtures.artifacts[target]
 if(image.sha256!==artifact.link)throw Error('Wrong linked image')
 const binary=Uint8Array.from(atob(artifact.data),c=>c.charCodeAt(0))
 const cpu=allocation.cpu==='cortex-m0plus'?6:8
 const address=0x20000000+allocation.entries.find(e=>e.id==='voice').placement.sram
 const x=new WebAssembly.Instance(new WebAssembly.Module(Uint8Array.from(atob(fixtures.wasm),c=>c.charCodeAt(0)))).exports
 new Uint8Array(x.memory.buffer,x.input(),1140).set(binary)
 const rc=x.replay(cpu,address,route)
 if(rc)throw Error('Loader or Pulse refused at step '+rc)
 const rows=Array.from({length:4},(_,i)=>{
  const [sink,...pcm]=new Int32Array(x.memory.buffer,x.output()+132*i,33)
  return {first:32*i,sink:sink?'B':'A',pcm}
 })
 return {format:'miniMIDI.WORKBENCH/1',edit:{target,route,pb,rr,pin},board,allocation,timing,decision,
   image236:artifact,operation:{frame:64,route236:route},rows}
}
