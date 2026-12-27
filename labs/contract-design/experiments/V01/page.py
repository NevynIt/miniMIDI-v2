from pathlib import Path
import json,csv,base64,re
rows=list(csv.reader(open('build/native')))
sizes=re.findall(r'^\s*(\d+)\s+0\s+\d+.*\.elf$',Path('evidence.txt').read_text(),re.M)
assert len(sizes)==8 and len(rows)==10
html="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Shared windows · miniMIDI V01</title>
<style>
*{box-sizing:border-box}body{background:#f6f5ee;color:#153a32;font:17px/1.5 system-ui;margin:auto;max-width:950px;padding:4vw}
a{color:inherit}header{display:flex;justify-content:space-between;border-bottom:1px solid #becac1;padding-bottom:1em}
header a{font-weight:bold;text-decoration:none}h1{font-size:clamp(28px,5vw,48px);line-height:1.1}
section{background:#13352f;color:white;padding:4%;border-radius:18px}
#cells{display:grid;grid-template-columns:repeat(8,1fr);gap:5px;margin:18px 0}
#cells div{background:#335750;padding:10px 0;text-align:center;border-radius:8px;font-size:14px}
#cells b{display:block;font: bold 15px monospace;margin:10px 0}#cells .now{background:#cafa81;color:#142d23}
input{width:100%;accent-color:#cafa81}select{font:inherit;padding:5px}meter{width:100%;height:24px}
nav{display:flex;flex-wrap:wrap;gap:14px} @media(max-width:680px){#cells{grid-template-columns:repeat(4,1fr)}}
</style>
<header><a href="/minimidi" aria-label="miniMIDI Labs">▥ miniMIDI</a><a href="../">Contracts</a></header>
<main><h1>Who hears the edit?</h1>
<p>V01 · Offline validation. Follow sample 31 in cell 1. A writer prepares it three blocks ahead. The first reader copies it at block 9. A later edit changes what the next reader sees.</p>
<section><label>Block <output></output><input type="range" min="6" max="15" value="10"></label>
<div id="cells"></div><p role="status"></p></section>
<h2>Cost of the same history edit</h2>
<label>Target <select><option>RP2040</option><option>RP2350</option></select></label>
<div id="cost"></div>
<p>Linked Thumb text in bytes, including required helpers. All paths matched the same native and WebAssembly trace. The lean lease initializes only the ownership fields. These sizes do not measure execution time.</p>
<p>The local owner can read and edit directly in order. External transfers still need a reserved lifetime and synchronized completion. This silent trace shows memory visibility, not a sound render.</p>
<h2>Replay files</h2><nav>FILES</nav><p>Audio Buffers · D01, D06, D12 · v1 USB cursor offsets and R207 PCM fixture.</p></main>
<script>
const rows=ROWS,sizes=SIZES,slider=document.querySelector('input'),chip=document.querySelector('select');
function draw(){
 const t=+slider.value;
 document.querySelector('output').value=t;
 document.querySelector('#cells').innerHTML=rows[t-6].slice(1).map((v,i)=>{
 const d=((i-t+20)%8)-4;
 return '<div class="'+(d?'':'now')+'">Cell '+i+'<b>'+v+'</b>'+(d>0?'+'+d:d||'Now')+'</div>';
 }).join('');
 document.querySelector('[role=status]').textContent=t<9?'Prepared · 12000':t===9?'Current · first reader copies 12000':t<14?'History · earlier copy 12000, later read −6000':'Recycled · 0, earlier copy still 12000';
 document.querySelector('#cost').innerHTML=['Masked pointer','D01 edit','R207 leases','Lean leases'].map((name,i)=>{
 const v=sizes[chip.selectedIndex*4+i];return '<p>'+name+' · '+v+' B<meter max="620" value="'+v+'"></meter></p>';
 }).join('');
}
slider.oninput=chip.onchange=draw;draw();
</script></html>"""
files=['README.md','CHECKS.md','path.cpp','test.cpp','check.sh','prepare.py','handoff.json','evidence.txt']
links=''.join(f'<a download="{f}" href="data:application/octet-stream;base64,{base64.b64encode(Path(f).read_bytes()).decode()}">{f}</a>' for f in files)
page=html.replace('ROWS',json.dumps(rows)).replace('SIZES',json.dumps(sizes)).replace('FILES',links)
Path('index.html').write_text(page)
out=Path('../../web/V01')
out.mkdir(exist_ok=True)
(out/'index.html').write_text(page)
