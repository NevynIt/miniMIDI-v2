from pathlib import Path
import json,html,shutil
src=Path(__file__).parent
base=Path('/mnt/data/Circuit')
dest=base/'R201'
dest.mkdir(exist_ok=True)
proof=dest/'r191'
shutil.copytree(base/'R191/site',proof,dirs_exist_ok=True)
for name in ['index.html','app.js']:shutil.copy(src.parent/'r191'/name,proof/name)
site=dest/'r199'
shutil.copytree(proof,site,dirs_exist_ok=True)
studio='/minimidi/usb-descriptors/circuit/'
links=[('Studio · play 47 projects',studio),('Arrange','/minimidi/sequencer/circuit.html'),('Slice samples','/minimidi/mmedia/assets/recorder.html'),('Hear presets','patch.html'),('Control','/minimidi/apc-emulator/circuit/'),('Mix & FX','/minimidi/patchbay/r196/'),('Exchange','/minimidi/object-store/?exchange'),('Check one edit','/minimidi/virtual-rig/r191/')]
(site/'gallery.json').write_text(json.dumps(links,indent=2))
formats=[
 'Projects · one or both ZIPs, NCS files or Pack folder',
 'Projects · one ZIP, one NCS or Pack folder',
 'Samples · WAV or unzipped folder · no ZIP',
 'Synth presets · one Tracks ZIP or CPB · no Rhythm',
 'Controller · NCS, SYX, CPB or folder · no ZIP',
 'Projects and FX · one ZIP, NCS, NCG or folder',
 'Convert · one ZIP, NCS, Pack folder or Exchange MMP1',
 'Inspect · one ZIP, NCS, Tracks CPB or Pack folder']
nav=''.join(f'<a href="{url}"><strong>{label}</strong><span>{hint}</span></a>' for (label,url),hint in zip(links,formats,strict=True))
data=json.loads((base/'R199/scenes.json').read_text())
table=''
for i,line in enumerate((base/'R198/audit.jsonl').read_text().splitlines()):
 ref=json.loads(line)
 rows=[r for r in data['rows'] if r['idx']==i]
 assert len(rows)==ref['scenes'] and any(r['advanced'] for r in rows)
 for key in ['frames','hits','waves','missing','conflicts','silentSynth','rejected']:
  assert sum(r[key] for r in rows)==ref[key]
 assert min(r['peak'] for r in rows)>0
 gap='Estimated synth' if i<31 else 'Estimated sample defaults'
 if ref['conflicts']:gap+=f" · {ref['conflicts']} disputed hits"
 pack=['Factory','DLR','Shadow Child','Rhythm'][(i>=16)+(i>=23)+(i>=31)]
 table+=f'<tr><td>{pack}</td><td>{html.escape(rows[0]["name"])}</td><td>{len(rows)}</td><td>{gap}</td></tr>'
intro=f'''<style>nav{{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,320px),1fr));gap:8px}}nav span{{display:block;font-size:14px;color:#d4e4e6}}nav a:first-child span{{color:#163d34}}nav a:hover{{background:#385051}}nav a{{padding:10px 15px;border-radius:8px;background:#233135;text-decoration:none}}nav a:first-child{{background:#89ebc8;color:#142222;font-weight:700}}summary{{padding:10px 0;color:#ffcb86}}td,th{{text-align:left;padding:6px;border-bottom:1px solid #384348}}table{{font-size:clamp(11px,2vw,15px);width:100%;overflow-wrap:anywhere;table-layout:fixed}}th:nth-child(3){{width:14%}}</style>
<h1>Circuit listening desk</h1>
<p>Use hosted Studio for the latest sample retrigger updates. Choose Hear presets for individual synth sounds. Each page opens its own local files.</p>
<nav>{nav}</nav>
<p>In Studio select both official archives, wait for 47 projects, then choose Play all. The selector can be empty during preparation. <a href="https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738">Get Tracks</a> · <a href="https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986">Get Rhythm</a></p>
<details><summary>Empty preset list? Choose the right file</summary>
<p><b>Hear presets</b> accepts Tracks.zip or one CPB. Select a bank, then a preset. Rhythm.zip has samples and no CPB. Use Studio for Rhythm. The original R194 Local Tracks bank control expects an extracted CPB. A ZIP triggers “Unknown bank length”.</p>
<p>Arrange and Exchange accept one ZIP at a time (31 Tracks or 16 Rhythm sessions). Mix & FX lists 31 or 17 including Grid FX and reports “Choose one ZIP up to 64 MiB” for both. Slice samples needs a WAV or unzipped folder. Control needs individual NCS, SYX, CPB or an unzipped folder. Pattern proof below lists 63 Tracks files including banks, or 16 Rhythm sessions.</p></details>
<details><summary>R199 baseline · 47 projects · 445 scenes · playback limits</summary>
<p>Every project advanced and every scene produced nonzero PCM in a muted test with shortened playback. Scene order and timbres remain estimates. No hardware listening comparison.</p>
<table><tr><th>Pack</th><th>Project</th><th>Scenes</th><th>Limit</th></tr>{table}</table></details>
<details><summary>Exchange matrix · first lane only</summary><p>Tracks ↔ miniMIDI and Rhythm ↔ miniMIDI retained the original session and archive for four test projects. Tracks → Rhythm lost 8 of 23 Shadow Child notes. Rhythm → Tracks retained 5 DN 1 triggers. Cross-model tests project notes into a template. Samples, patches and arrangements do not transfer. Keep the original.</p></details>
<h2>Pattern proof</h2>'''
p=site/'index.html'
p.write_text(p.read_text().replace('<h1>Pattern proof</h1>',intro).replace('<title>Pattern proof','<title>Circuit listening desk'))
p=(base/'R194/index.html').read_text()
line=next(l for l in p.splitlines() if l.startswith("$('file').onchange"))
p=p.replace(line,(src/'patch.js').read_text()).replace('accept=".cpb"','accept=".cpb,.zip"').replace('Local Tracks bank','Tracks ZIP or CPB').replace('<label>Preset','<label>Bank<select id=bank><option>Copper Ladder</option></select></label><label>Preset').replace('<script>',f'<p><a href="./">Circuit desk</a> · <a href="{studio}">Studio for Rhythm</a> · miniMIDI DSP Lab R194 Copper Ladder, R199 ZIP adapter · <a href="notices.txt">MIT</a> · <a href="https://github.com/101arrowz/fflate">Arjun Barrett, fflate 0.8.3</a> <a href="fflate.txt">MIT</a></p><script src="fflate.js"></script><script>')
p=p.replace('</style>', 'label,input,select{min-width:0;max-width:100%;box-sizing:border-box}label{grid-template-columns:minmax(0,1fr)}#report{overflow-wrap:anywhere}</style>')
p=p.replace('<section><label>Tracks ZIP',f'''<p>Choose one Tracks ZIP or one CPB bank, then a bank and a preset. Up to 64 MiB. NCS projects and Rhythm samples belong in <a href="{studio}">hosted Studio</a>. To load both ZIPs together, use Studio.</p><div id="progress" role="status">Built-in preset</div><section><label>Tracks ZIP''')
(site/'patch.html').write_text(p)
# Standalone gallery. Keep each owner's embedded notices and relative assets.
gallery=dest/'gallery'
shutil.copytree(site,gallery,dirs_exist_ok=True)
paths=['studio/','arrange.html','sample.html','patch.html','control.html','mix.html','exchange.html','proof/']
shutil.copytree(proof,gallery/'proof',dirs_exist_ok=True)
(gallery/'studio').mkdir(exist_ok=True)
for page in ('index','controller','exchange'):
 shutil.copy(base/f'R198/{page}.html',gallery/f'studio/{page}.html')
for name,source in zip(paths[1:3]+paths[4:7],['R192/index.html','R193/Recorder.html','R195/Circuit.html','R196/index.html','R197/index.html']):
 shutil.copy(base/source,gallery/name)
for page in gallery.rglob('*.html'):
 text=page.read_text()
 home='./' if page.parent==gallery else '../'
 text=text.replace('/minimidi/virtual-rig/r199/patch.html',home+'patch.html')
 text=text.replace('href="/minimidi"',f'href="{home}"').replace('../studio/Studio.html','https://ai.dweomyr.it/minimidi/usb-descriptors/studio/Studio.html')
 text=text.replace('../virtual-rig/r191/',home+'proof/').replace('../patchbay/r196/',home+'mix.html')
 for (_,url),relative in zip(links,paths):
  if url==studio: text=text.replace('href="'+url+'">hosted','href="https://ai.dweomyr.it'+url+'">hosted').replace('href="'+url+'">open both','href="https://ai.dweomyr.it'+url+'">open both')
  if url.startswith('/'):text=text.replace('href="'+url+'"','href="'+home+relative+'"')
 page.write_text(text)
(gallery/'gallery.json').write_text(json.dumps(list(zip([l for l,u in links],paths)),indent=2))
shutil.make_archive(str(dest/'Circuit-desk'),'zip',gallery)
