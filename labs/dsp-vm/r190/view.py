"""Generate an offline, file-local inspector containing only synthetic data."""
from bank import FIELDS
from pathlib import Path
import json

page = """<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width, initial-scale=1">
<title>Tracks · Patch lens</title>
<style>
body{background:#12181e;color:#eef6fa;font:16px system-ui;max-width:820px;margin:4vh auto;padding:1rem}
a,output{color:#71e4c4} button,input,select{font:inherit;margin:5px 0;padding:9px;max-width:100%;border-radius:6px}
button{color:white;background:#2e4052;border:0;margin-right:6px}
button[aria-pressed=true]{background:#71e4c4;color:#112630}
#map{display:grid;grid-template-columns:repeat(20,1fr);gap:3px;margin:16px 0}
i{aspect-ratio:1;background:#374048;border-radius:2px}
i.selected{outline:2px solid white}
</style>
<a href="/minimidi">▥ miniMIDI</a>　 DSP Lab / Tracks
<h1>Patch lens</h1>
<label>Inspect a local .cpb <input id=file type=file accept=".cpb"></label>
<p id=info role=status></p><nav id=slots></nav>
<div id=map aria-hidden=true></div>
<label>Field <select id=field></select></label>
<p><output id=detail></output></p>
<p>20 bytes per row · mint voice · violet matrix · amber macros · grey protected</p>
<p>Read only. No uploads or playback. Grey includes the name, packed flags and unknowns.</p>
<script>
const fields=FIELDS, get=id=>document.getElementById(id)
let bank,slot
for(const [k,v] of Object.entries(fields))get('field').add(new Option(k+' · '+v[0],k))
get('field').value='64'
function draw(){
 if(!bank)return
 const i=+get('field').value, start=512*slot
 get('map').replaceChildren()
 for(let n=0;n<340;n++){
  const el=document.createElement('i')
  if(fields[n])el.style.background=['#71e4c4','#bda2ff','#ffbf70'][n<124?0:n<204?1:2]
  el.style.opacity=n===i?1:0.25+0.75*Math.min(127,bank[start+n])/127
  if(n===i)el.className='selected'
  get('map').append(el)
 }
 get('detail').textContent='Slot '+slot+' · file byte '+(start+i)+' · raw '+bank[start+i]+' · guide range '+fields[i].slice(1).join('–')
 Array.from(get('slots').children).forEach((b,j)=>b.setAttribute('aria-pressed',j===slot))
}
function openBank(bytes,label){
 bank=null
 for(const id of ['slots','map','detail'])get(id).replaceChildren()
 if(bytes.length%512!==340||bytes.length>3924){get('info').textContent='Unrecognized length. Preserve original.';return}
 bank=bytes;slot=0
 get('info').textContent=label+' · '+bytes.length+' bytes · candidate slots from zero'
 for(let i=0;i<bytes.length;i+=512){
  const btn=document.createElement('button')
  btn.textContent=i/512+' · '+String.fromCharCode(...bytes.slice(i,i+16)).replace(/[^ -~]/g,'?')
  btn.onclick=()=>{slot=i/512;draw()}
  get('slots').append(btn)
 }
 draw()
}
get('field').onchange=draw
get('file').onchange=async e=>{
 const f=e.target.files[0]
 if(f)openBank(f.size>3924?[]:new Uint8Array(await f.arrayBuffer()),f.name)
}
openBank(EXAMPLE,'Synthetic example')
</script>"""
Path('lens.html').write_text(page.replace('FIELDS', json.dumps(FIELDS)).replace(
    'EXAMPLE', json.dumps(list(Path('example.cpb').read_bytes()))))
