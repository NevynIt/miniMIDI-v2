// Fixed-width observation ABI shared with replay.cpp. All indices are zero-based.
export const slots=7500, frames=32, rate=48000, length=slots*frames
export const fields='slot epoch writers present offer effective lane audio flagsA flagsB flagsC low high held other first second loss paused gates down pedal path1 path2 gen1 gen2 attacks releases stale duplicate notes1 notes2 count'.split(' ')
export const cols=fields.length, stride=cols+6*8+32*2+256
export const actions=['input','move','detach','attach','panic','resume']
export const paths=['Offline','USB','TDM']
export const results=['none','attack','release','sustained','pedal','stale','duplicate','orphan','muted','full','invalid','changed','dropped','silenced','resumed']
export const taps=['Switchback','Echo','Afterglow','Two PCs']
export const cases=[
  {id:'reference',trial:0,name:'R37 reference',slot:2197},
  {id:'frame',trial:1,name:'Lost PCM frame',slot:2197,offset:13},
  {id:'grant',trial:2,name:'Lost grant',slot:1632},
  {id:'midi',trial:8,name:'Lost MIDI frame',slot:1490,offset:4},
  {id:'missing',trial:3,name:'Missing note-off',slot:1490},
  {id:'pair',trial:4,name:'Two PCs, same note',slot:2210},
  {id:'stale',trial:5,name:'Stale USB route',slot:2201},
  {id:'pedal',trial:7,name:'Unplug with sustain',slot:2220},
  {id:'stuck',trial:6,name:'Stuck C4',slot:2260},
  {id:'panic',trial:6,name:'Panic and resume',slot:2260,panic:2260,resume:2400}
]
export function writers(row,live=false) {
  let s=''
  for (let i=0;i<16;++i) {
    const n=(row.writers>>>(2*i))&3
    s+=row.epoch && (!live || (row.present&(1<<n)))?'ABC'[n]:'-'
  }
  return s
}
export function keys(row) {
  const keys=[]
  for(let i=0;i<=36;++i) if (((i<32?row.low:row.high) >>> (i%32)) & 1) keys.push(i+48)
  return keys
}
export function pitches(mask) {
  const values=[]
  for(let i=0;i<32;++i) if((mask>>>i)&1) values.push(60+i)
  return values
}
export function run(engine,scenario,capture=null) {
  const {trial,panic=slots,resume=slots}=scenario
  if(engine.stride()!==stride*4) throw Error('Incompatible observation format')
  engine.start(trial,panic,resume)
  const pcm=new Int16Array(length*4), data=new Uint32Array(slots*cols), events=[]
  const row=k=>Object.fromEntries(fields.map((f,i)=>[f,data[k*cols+i]]))
  const buffer=engine.memory.buffer
  for (let k=0;k<slots;++k) {
    const ptr=engine.step(), v=new Uint32Array(buffer,ptr,stride)
    if(v[0]!==k || v[cols-1]>6) throw Error('Invalid slot '+k)
    capture?.(v,k)
    data.set(v.subarray(0,cols),k*cols)
    for (let j=0;j<v[cols-1];++j) {
      const o=cols+8*j
      const [action,src,path,gen,seq,msg,result,gates]=v.subarray(o,o+8)
      events.push({slot:k,frame:k*frames,action:actions[action],pc:action<4?src+1:0,
        path:paths[path],gen,seq,midi:msg?msg.toString(16).padStart(6,'0').toUpperCase():'-',
        result:results[result],gates})
    }
    pcm.set(new Int16Array(buffer,ptr+4*(cols+6*8),frames*4),k*frames*4)
  }
  return {pcm,data,events,row,scenario}
}
// Run-length encoding of observed state. Each interval includes its start only.
export function ownership(trace) {
  const lines=['start_slot,end_slot,epoch,assigned,present,flags_A,flags_B,flags_C,offered,effective,loss_offset,down_switchback,held_switchback,held_afterglow,played_switchback,played_afterglow,panic,gates,down,sustain,path_1,path_2,gen_1,gen_2,attacks,releases,stale,duplicates,notes_1,notes_2']
  let from=0,last=''
  for(let k=0;k<=slots;++k) {
    const r=k<slots?trace.row(k):null
    const state=r?[r.epoch,writers(r),writers(r,true),r.flagsA,r.flagsB,r.flagsC,r.offer,r.effective,
      r.loss<frames?r.loss:'-',keys(r).join(' ')||'-',r.held,r.other,r.first,r.second,r.paused,r.gates,
      r.down,r.pedal,paths[r.path1],paths[r.path2],r.gen1,r.gen2,r.attacks,r.releases,r.stale,r.duplicate,
      pitches(r.notes1).join(' ')||'-',pitches(r.notes2).join(' ')||'-'].join(','):''
    if (state!==last) {
      if(last) lines.push([from,k,last].join(','))
      from=k
      last=state
    }
  }
  return lines.join('\n')+'\n'
}
export function wave(pcm,tap) {
  const bytes=new ArrayBuffer(44+length*2), dv=new DataView(bytes)
  const label=(o,t)=>[...t].forEach((c,i)=>dv.setUint8(o+i,c.charCodeAt(0)))
  const u32=(o,n)=>dv.setUint32(o,n,true), u16=(o,n)=>dv.setUint16(o,n,true)
  label(0,'RIFF'); u32(4,bytes.byteLength-8); label(8,'WAVEfmt '); u32(16,16)
  u16(20,1); u16(22,1); u32(24,rate); u32(28,rate*2); u16(32,2); u16(34,16)
  label(36,'data'); u32(40,length*2)
  for(let f=0;f<length;++f) dv.setInt16(44+2*f,pcm[f*4+tap],true)
  return bytes
}
