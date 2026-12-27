import base64, hashlib, html, sys
from pathlib import Path
z=Path(sys.argv[1])
src=Path('r198')
out=src/'site'
b=Path('build/r198')
seq=b/'labs/sequencer/r192'
def enc(p):return base64.b64encode(p.read_bytes()).decode()
web=(src/'webtracks.js').read_bytes()
assert hashlib.sha256(web).hexdigest()=='f6d6f7c0168da032516d3a60cf507e37556778b2d6937209589dd5fa62ad6dc3'
code='const parseTracks=(()=>{'+web.decode().replace('export ','')+';return parseNCS})();\n'
code+=(seq/'profile.js').read_text()
code+='\nconst clock=wasm("'+enc(seq/'clock.wasm')+'"), voice=wasm("'+enc(b/'voice.wasm')+'"), copper=decode("'+enc(z/'R194/example.cpb')+'");\n'
code+='\nconst exchange=(()=>{'+(z/'R197/core.js').read_text()+';return {parse,bundle,unpack,fixture}})();\n'
zipjs=(z/'R197/zip.js').read_text()
code+='\n'.join(line for line in zipjs.splitlines() if 'continue' not in line).replace('entries.push({name,','entries.push({name,size,').replace('count<=200000&&size<=169092','count<=134217728&&size<=134217728').replace('new TextDecoder()', "new TextDecoder('utf-8',{fatal:true})")+'\n'
code+=(src/'render.js').read_text()+(src/'desk.js').read_text()
licenses='\n\n'.join(p.read_text() for p in (src/'WEBTRACKS-LICENSE',z/'R197/fflate.txt',z/'R197/LICENSE',z/'R194/runtime/NOTICE.md',z/'R194/runtime/LICENSE'))
page=(src/'page.html').read_text().replace('NOTICES',html.escape(licenses))
(out/'index.html').write_text(page.split('</body>')[0]+'<script>'+ (z/'R197/fflate.js').read_text()+'</script><script>\n'+code+'\n</script></body></html>')
for name,path in [('exchange','R197/index.html'),('controller','R195/Circuit.html')]:
 s=(z/path).read_text().replace('</header>','</header><a style="color:inherit" href="./index.html">← Studio playlist</a>',1)
 (out/(name+'.html')).write_text(s)
