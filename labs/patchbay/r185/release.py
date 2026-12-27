from pathlib import Path
import sys, subprocess as sp, hashlib, shutil
from zipfile import ZipFile, ZIP_DEFLATED

src=Path(__file__).resolve().parent
root=Path('/mnt/data/Crossing-1.5')
out=Path(sys.argv[1]).resolve()
out.mkdir()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(*args,at=src):sp.run(args,cwd=at,check=True)
run('sha256sum','-c','--quiet',src/'pins.sha256',at=root)
for i in range(177,185):
    folder=root/f'R{i}'
    dest=out/folder.name
    for rel in ['SHA256SUMS']+[line.split(maxsplit=1)[1] for line in (folder/'SHA256SUMS').read_text().splitlines()]:
        p=folder/rel
        assert p.resolve().is_relative_to(folder) and not p.is_symlink() and p.suffix.lower() not in ('.key','.p12','.pem','.jks')
        (dest/rel).parent.mkdir(exist_ok=True,parents=True)
        shutil.copy2(p,dest/rel)
    run('sha256sum','--quiet','-c','SHA256SUMS',at=dest)
shutil.copytree('/mnt/data/R176',out/'R176')
for line in (out/'R176/checks.txt').read_text().splitlines()[1:3]:
    digest,file=line.split()
    assert sha(out/'R176'/file)==digest
for doc in ['one-minimidi.md','build-record.md']:
    (out/('template.md' if doc.startswith('build') else doc)).write_bytes(sp.check_output(['git','show','5229c4c:docs/'+doc]))
shutil.copytree(src/'evidence',out/'evidence')
(out/'review').mkdir()
for p in src.iterdir():
    if p.is_file():shutil.copy2(p,out/'review'/p.name)
with ZipFile(out/'MIDI-Room.zip','w',ZIP_DEFLATED) as z:
    for p in sorted((out/'R182').rglob('*')):
        if p.is_file():z.write(p,p.relative_to(out))
pin='121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838'
rows=[
('Android native',176,'R176/miniMIDI-Crossing-1.5.apk','Host JNI + prior AVD','android','Android','Original ARM64 library rebuilt exactly. The prior x86-64 session recovered Violin and AAEEA. The extracted touch UI passed mock keyboard, P85, Files, Grid and service controls.','16 parts and 64 voices in a digital test. Phone timing, sleep and USB remain open. Save before stopping the service. Export before replacing a test-signed build.'),
('miniMIDI Studio',181,'R181/Studio.html','Muted Chromium','studio','USB descriptors','Open the HTML and enable sound locally. AEA, AAEEA, Grid, dial feedback, labels, clipboard, reconnect and stopped reload passed. The browser reopened the Android Viola edit.','64 MiB initial WASM. Keep foreground and finish a take before export. Use prepared media. Classic handles older workflows. Serial tests used simulated v1 consoles.'),
('MIDI Room',182,'MIDI-Room.zip','Two browser clients','room','Virtual Rig','Extract, enter R182 and run node room/server.mjs with Node 22. Two loopback seats kept independent views, followed steps, recorded and undid a live overdub, and recovered the Android take.','64–128 MiB per live instance. Manual checkpoint only. Save before 30 minutes or 16,000 actions. A-only clipboard shortcut. Macro and label parity remain open.'),
]
for name,arch,cpu,mem in [('Linux Pi Zero','armhf','ARM1176','2,044,232'),('Linux Pi Zero 2 W','arm64','Cortex-A53','2,045,192')]:
    rows.append((name,180,'R180/crossing15-'+arch+'.tar.gz','QEMU '+cpu,'linux15','APC emulator',f'{mem} B player. Headless boot, fake inventory, HAT, four arrangements, drum trims, AEA, AAEEA and Android return passed. Staged install and removal preserved the travel files.', 'Select by userspace ABI. One monitor, 32 MiB projects, 60 s RAM prints. Finish takes and save before power loss. Actual scheduling, HAT, systemd and network recovery remain open.'))
for name,stem,flash,ram,gap in [('Waveshare RP2040-PiZero','waveshare_rp2040_pizero',2025460,202676,34892),('WeAct RP2350B','r9_weact',1996464,179736,319976),('RP2040-Zero','waveshare_rp2040_zero',2016956,190088,47480),('YD-RP2040','yd163',2016940,190088,47480)]:
    rows.append((name,183,'R183/firmware/'+stem+'.uf2',('M33' if stem=='r9_weact' else 'M0')+' + host simulation','four','mMedia',f'{flash:,} B flash · {ram:,} B static · {gap:,} B heap ceiling. Full linked replay and stopped reopen matched. Modeled FAT16 selected all 136 choices and retried after missing media.', 'One second per take plus overdub. Up to 12 voices. SD banks exclude host and peer. Use CDC for scene edits. No full touch mixer, clipboard or long recorder. Export before BOOTSEL installation resets saves. '+('Isolate the HAT.' if stem.startswith('waveshare') else 'Match the exact standalone board.')))
rows.append(('Waveshare RP2350-USB-C · 34641',184,'R184/WS34641-R184.uf2','Hub model + M33 subset','hub','Stack Boot','144 MHz, 485,376 B flash, 447,580 B static, 32 KiB stack and 52,132 B gap. ARM ran a short 1,440-frame take and undo. Host simulation saved twice and recovered Android media.','Full concert and held page edit are unverified on this adapter. Full replay passed separately on shared code. No verified continuous streaming, full panel editing or board-to-phone round trip.'))
head="""<nav><a href="#results">Checks</a><a href="#hub">Red hub</a><a href="#packages">Downloads</a><a href="build-record.md">Record</a></nav></header>
<main><div class="hero"><div><div class="k">26 December 2026 · R185 · Offline comparison</div><h1>Crossing 1.5</h1>
<p>One Android song, ten targets. Start with Studio, then try the same split, scene chain and recorded loop on another player.</p></div>
<aside><b>Software candidates only</b><p>All five UF2s rebuilt exactly. Four ran the full concert in emulation. The new USB-C board needs a sustained recording test. Keep travel installations intact.</p></aside></div>
<section id="results"><div class="top"><h2>Six reference checks</h2><a href="one-minimidi.md">Requirements</a></div>
<div class="scroll" tabindex="0"><table><thead><tr><th>Target</th><th>Evidence</th><th>Start</th><th>Play</th><th>Follow</th><th>Render</th><th>Recover</th><th>Exchange</th></tr></thead><tbody>"""
md=['''# Crossing 1.5 · 26 December 2026

[Offline index](index.html) · [Requirements](one-minimidi.md) at 5229c4c040f8287f947511c8edb7b0ec89a61dc7 · [Checklist](template.md) · [Hashes](artifacts.sha256)

Previous comparison R171, Crossing v1. Android labs/android/r170 at '''+pin+'''. [Changes since R170](R178/android-delta.txt) include R172 monitor separation, R173 resource admission and tape, R174 trims and Files, R175 GM and balance, R176 recovery and arrangement. MMP1 / M164 v1 reference, no migration for Crossing. [Actions](R178/actions.inc) and [fixture](R178/pack/Crossing.mmp) from R178 e440397. [Exact comparison](evidence/compare.txt) covers 59 ordered events, 400,000 stereo PCM16 LE frames at 48 kHz and generation 3. Zero tolerance before output conversion.

| Target | Package and recipe | Evidence | Start | Play | Follow | Render | Recover | Exchange |
|---|---|---|---|---|---|---|---|---|''']
cards=[];diff=[];hashes=[]
for i,(name,n,file,env,log,owner,proof,limits) in enumerate(rows):
    folder='R'+str(n)
    rev=pin if n==176 else (out/folder/'REVISION').read_text().strip()
    guide='R176/miniMIDI-Crossing-1.5.pdf' if n==176 else folder+'/README.md'
    record='R176/checks.txt' if n==176 else 'R184/results.txt' if n==184 else folder+'/build-record.md'
    trail='evidence/'+log+'.txt'
    digest=sha(out/file)
    hashes.append(digest+'  '+file)
    grades=['Pass']*6 if n!=184 else ['Pass','Untested','Untested','Untested','Pass','Untested']
    marks=''.join('<td><span class="'+('ok' if g=='Pass' else 'limited')+'">'+g+'</span></td>' for g in grades)
    head+=f'<tr><th><a href="#p{i}">{name} ↘</a></th><td>{env}</td>{marks}</tr>'
    links=f'<a href="{guide}">Manual</a><a href="{trail}">R185 log</a><a href="{record}">Owner evidence</a>'
    if n>=183:links+='<a href="R179/CROSS15.BIN" download>38 MiB bank</a>'
    cards.append(f'<article id="p{i}"><div class="top"><div class="k">{folder} · {owner}</div><a href="#results">Checks ↑</a></div><h3>{name}</h3><small>{env}</small><p>{proof}</p><p>{limits}</p><a class="art" download href="{file}">{Path(file).name} ↓</a><p class="links">{links}</p><details><summary>SHA-256 and handoff revision</summary><code>{digest}<br>{rev}</code></details></article>')
    md.append(f'| {name} | [Download]({file}) · [Guide]({guide}) | {env} [Run]({trail}) · [Record]({record}) | '+' | '.join(grades)+' |')
    diff.append(f'### {name} · {owner} · {rev}\n\n{proof}\n\n{limits}')

body="""</tbody></table></div><p class="small">Pass covers the reference in the named software environment. Untested means the complete check has no adapter result. Physical results are untested throughout. Accompanying controls and limits vary.</p></section>
<div class="facts"><article><div class="k">From Violin to Viola</div><p>Mute without losing the beat. Chain AEA with 8 and 16 steps. Save AAEEA. Seven files returned to Android JNI stopped, with both lengths intact. Room kept its take.</p>
<div class="links"><a href="R181/AAEEA.mmp">Violin</a><a href="R181/Android.mmp">Viola</a><a href="evidence/compare.txt">Comparison</a></div></article>
<article><div class="k">Four rows or all 32</div><p>Follow 4 → 5 and 8 → 9. Jump and wrap. A held edit stays at step 4, while the other seat sees all 32. The original loop survives unload, overdub and undo.</p>
<div class="links"><a href="evidence/room.txt">Two seats</a><a href="evidence/studio.txt">Studio</a><a href="evidence/touch.txt">Android touch</a></div></article></div>
<section id="hub"><h2>New board · the red hub</h2><p>Native host → APC, piano, stick and stereo card. The software model delivered 110 lamp packets and 41 audio packets, muted on storage loss and recovered. The shared storage test also exposed stalls far beyond an audio block. Keep deployment on hold.</p>
<div class="links"><a href="R184/README.md">APC controls and LED codes</a><a href="evidence/hub.txt">Hub test</a><a href="evidence/media.txt">Storage timing</a><a href="R179/README.md">Bank guide</a></div></section>
<section id="packages"><div class="top"><h2>Downloads and limits</h2><a href="artifacts.sha256">Checksums</a></div><p>Preserve original files. Use a fresh copy of the bank. Replacing a working bank erases saves. Never install a standalone UF2 on Delta. No hardware installation is authorized by this review.</p><div class="cards">"""
tail="""</div></section><nav><a href="review/README.md">Reproduce</a><a href="R178/android-delta.txt">Android changes</a><a href="R178/pack/GM/NOTICE.txt">Bank notices</a><a href="R178/pack/LICENSE.txt">Pocket license</a><a href="#results">Top ↑</a></nav></main></html>"""
(out/'index.html').write_text((src/'top.in').read_text()+head+body+''.join(cards)+tail)
md.append("""
## Release decision and carryover

Offer the comparison for offline use only. Hold physical release. No stale baseline substitutions identified. Earlier v1 adapter checks alone do not qualify 1.5. Physical timing, power, LEDs and real drivers are untested. Android ARM64 passed packaging and native library comparison. The prior emulator run is [supplied evidence](R176/checks.txt). Android grades combine source JNI, a [mock UI](evidence/touch.txt) and that prior run. The old R170 record inside dependency archives is historical.

1 and 5 · Mute keeps playback and edits. Phone navigation, service stop and reset are distinct. Mobile recovery does not guarantee unfinished takes. Linux checkpoints can lag. Room recovery needs manual saving. RP boards reopen committed saves. Use explicit saves and keep originals.

2 and 3 · Studio and Room exercise touch sweeps, Files, Grid and shared state. Room seats follow 4 → 5, 8 → 9 and wrap with the original edit retained. Full player tests cover A–E, 1–32 steps and up to eight entries. AEA changes at 8/16. AAEEA survives reload. Check macro, dial, label and clipboard differences in the owner records. CDC or panel actions replace mobile navigation. Missing controls are not memory measurements.

4 and 6 · Linux ARMv6 and ARM64 plus Studio exported Violin to the Android host engine and recovered Viola. Room returned its edited tape. [Seven stopped JNI opens](evidence/compare.txt) independently checked both lengths and the five scene entries. The [compact exchange](evidence/media.txt) used Android JNI → RP model → JNI, not physical CDC. The five projects, Pocket and TimGM in the APK matched the staged media. All 128 GM programs and eight kits sounded in the compact host test. Linked R183 selected all and sampled four. Preserve MMP files, original banks, notices and corresponding source. Unsupported formats or large projects need prepared media. Do not silently substitute sounds.

## USB-C commissioning hold

R184 grades 1 and 5 cover simulated quiet startup, local note, discovery, loss, Panic and resume. Partial 2, 3, 4 and 6 results stay Untested for the complete board sequence. [Shared replay](evidence/media.txt) ran separately. Stack Boot should replay the held edit, split and full one-second pair through the integrated adapter and return the checkpoint to Android. Demonstrate sustained streaming while servicing the hub before claiming live polyphony. Six pipes used 4,608 B scratch and estimated 306,931 of 900,000 ns periodic. The slow MSC model accumulated 126,624 ms of cost on the Pocket replay. That is a model, not an observed device time.

See [board guide](R184/README.md) for the unmodified cold-attached native hub, single supply, optional GP12/13 PIO device, reserved SPI0, GP16 progress and errors, supported card and BOOTSEL. Only the captured 001f:0b21 stereo profile is in scope. Real enumeration, PIO timing, hub current, actual root behavior and clock drift remain open. No live stick replacement. Never replace the master bank with a used checkpoint.

## Target differences and next checks

Each named owner should recheck the listed limits and repeat affected checks on its adapter. Future physical work needs separate authorization. Keep travel installations unchanged.
""")
(out/'build-record.md').write_text('\n'.join(md+diff))
hashes.append(sha(out/'R179/CROSS15.BIN')+'  R179/CROSS15.BIN')
(out/'artifacts.sha256').write_text('\n'.join(hashes)+'\n')
run('sha256sum','-c','artifacts.sha256',at=out)
