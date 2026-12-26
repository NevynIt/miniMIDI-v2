import {instantiate} from './performance.mjs'

const expected={
  events:'f3b17c12d89c74f8b853597d37d84458ec65adff19156650c3eae969822d3545',
  pcm:'ea5a3269d34e4f38edc3ef00eacf6364f5ebf917cc2ed788fce35db82197299d',
  after:'82d58b88ee2561b37da85843e91e55e519cf6a9188693e7ef3e4ba722e493330',
  edit:'7f4221909c38c52b29cd113e16a18a382d56429bf6afec7c80726da872924230',
}
export async function replay(module,project,block){
  const x=instantiate(module)
  const data=(ptr,len)=>new Uint8Array(x.memory.buffer,ptr,len)
  data(x.input(),project.length).set(project)
  const rc=x.start(project.length,block)
  if(rc||x.rows()!==59)throw Error('Replay failed at check '+rc)
  const events=data(x.trace(),x.rows()*12).slice()
  const pcm=data(x.audio(),400000*4).slice()
  const after=data(x.output(),x.sizeOut()).slice()
  const p=x.buffer(after.length)
  data(p,after.length).set(after)
  if(!x.load()||!x.cmd(10,1,6,0))throw Error('Hybrid edit failed')
  const n=x.save()
  const edit=data(x.data(),n).slice()
  const outputs={events,pcm,after,edit}
  if(!crypto.subtle)throw Error('Use HTTPS or localhost to verify the replay.')
  for(const [key,bytes] of Object.entries(outputs)){
    const sha=await crypto.subtle.digest('SHA-256',bytes)
    const hex=Array.from(new Uint8Array(sha),v=>v.toString(16).padStart(2,'0')).join('')
    if(hex!==expected[key])throw Error(key+' differs from Crossing v1')
  }
  return outputs
}
