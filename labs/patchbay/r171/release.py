"""Assemble a relocatable review copy. Never edit the original handoffs."""
import hashlib
from html import escape
from pathlib import Path
import shutil
import subprocess as sp
import sys
import zipfile
from catalog import rows,checks,player,requirements

here=Path(__file__).resolve().parent
base, out = (Path(arg).resolve() for arg in sys.argv[1:])
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def validate(path):
    sp.run(['sha256sum','-c','--quiet',path],cwd=path.parent,check=True)
sp.run(['sha256sum','-c','--quiet',here/'pins.sha256'],cwd=base,check=True)
out.mkdir()
for n in range(164,171):
    name=f'R{n}'
    folder=base/name
    validate(folder/'SHA256SUMS')
    # Only export the files covered by each pinned manifest.
    for rel in ['SHA256SUMS']+[line.split(maxsplit=1)[1] for line in (folder/'SHA256SUMS').read_text().splitlines()]:
        p=folder/rel
        assert p.resolve().is_relative_to(folder) and not p.is_symlink()
        assert p.suffix.lower() not in ('.key','.p12','.pfx','.jks','.pem')
        dest=out/name/rel
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(p,dest)
    validate(out/name/'SHA256SUMS')
logs = here/'evidence' if (here/'evidence').is_dir() else here.parent/'evidence'
shutil.copytree(logs,out/'evidence')
review=out/'review'
review.mkdir()
for f in here.iterdir():
    if f.is_file() and f.suffix in ('.md','.py','.sh','.sha256','.java','.cpp','.cjs','.in'):
        shutil.copy2(f,review/f.name)

def href(text,path):
    assert (out/path).is_file(),path
    return f'<a href="{path}">{escape(text)}</a>'

md=['''# Crossing v1 · 22 December 2026

[Release index](index.html) · [Requirements](R164/baseline/one-minimidi.md) · [Replay](R164/baseline/COMMON.md) · [Source verification](evidence/pins.txt)

## Common baseline

First coordinated set, with no prior known-good nine-target release. Applied playhead follow is part of this pin. No stale fixture, player or action revision found.

| Item | Revision or evidence |
|---|---|
| Requirements and checklist | `'''+requirements+'''` |
| Player | labs/virtual-rig `'''+player+'''` · [component revisions](R164/baseline/COMMON.md) · [packaging revision](R164/REVISION) |
| Project | [Crossing](R164/reference/Crossing.mmp), generation 2 MMP1 with M164 v1. No migration. Keep legacy formats separate. [Assets and hashes](R164/results/baseline.sha256) |
| Replay | [Actions](R164/reference/actions.inc) and [59 deliveries](R164/results/events.csv) from the player pin. Twelve bytes per event, absolute uint64 LE frame, neutral cable and short MIDI. [Comparison](evidence/compare.txt) covers 400,000 stereo PCM16 LE frames at 48 kHz, zero tolerance before output conversion. |

## Target results

The nine reference rows below grade the named offline environments. Pass does not imply hardware qualification. The three R166 entries require extra test storage. The next table overrides their render result for deployed capacity. All six physical checks are Untested on every applicable target.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|''']
cards=[]
matrix=[]
diffs=[]
hashes=[]
for i,row in enumerate(rows):
    path=row.path
    proof=f'evidence/{row.log}.txt'
    claim=f'{path}/build-record.md'
    guide=f'{path}/README.md'
    app=f'{path}/{row.artifact}'
    extra=f'{path}/{row.evidence}'
    size=(out/app).stat().st_size
    sha=digest(out/app)
    stamp=(out/path/'REVISION').read_text().split()[-1]
    hashes.append(f'{sha}  {app}')
    slots=['Pass']*6
    if row.number==166:slots[3]='Blocked';slots[5]='Pass †'
    marks=''.join('<td><span class="'+('limited' if s=='Blocked' else 'ok')+'">'+s+'</span></td>' for s in slots)
    matrix.append(f'<tr><th scope="row"><a href="#{row.key}">{row.name} ↘</a></th><td>{row.environment}</td>{marks}</tr>')
    links=[href('Guide and recovery',guide),href('Build record',claim),href('R171 run',proof),href('Target evidence',extra)]
    if row.number==170:links.extend([href('AVD session','R170/evidence/session.txt'),href('ABI checks','evidence/transfer.txt'),href('Emulator APK','R170/out/Crossing-x86_64.apk')])
    if row.number==168:links.append(href('Studio ZIP','R168/miniMIDI-Studio-Crossing.zip'))
    if row.number==165:links.append(href('HAT wiring','R165/WIRING.md'))
    if row.number==169:links.append(href('HAT wiring','R169/inputs/R162/WIRING.md'))
    cards.append(f"""<article id="{row.key}">
<div class="top"><div class="k">{path} · {row.owner}</div><a href="#results" aria-label="Return to results from {row.name}">↑</a></div>
<h3>{row.name}</h3><div class="small">{row.environment}</div><p>{row.test}</p>
<p><b>Limits</b>　{row.limit}</p><p><b>Next check</b>　{row.next}</p>
<p class="small">{row.guide}</p>
<a class="art" href="{app}" download>{Path(app).name} ↓</a>
<p class="small">{size:,} bytes · {row.resources}</p>
<div class="links">{' '.join(links)}</div>
<details><summary>SHA-256 and source revisions</summary>
<p>Package<br><code>{sha}</code></p><p>labs/{row.owner} · source<br><code>{row.revision}</code></p>
<p>Handoff<br><code>{stamp}</code></p>{href('Full manifest',path+'/SHA256SUMS')}</details>
</article>""")
    md.append(f'| {row.name} | [Package]({app}) · [SHA-256](artifacts.sha256) · [Recipe]({guide}) | {row.environment} · [R171]({proof}) · [Target]({extra}) | Pass | Pass | Pass | Pass | Pass | Pass |')
    diffs.append(f'| [{row.name}]({claim}) | {row.limit} | [Run]({proof}) · [Resource report]({claim}) · {row.resources} | {row.guide} | {row.owner} · {row.next} |')
md.append('''
### Additional environments and open results

| Scope | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| WeAct, RP2040-Zero and YD, deployed RAM subset only | Untested | Untested | Untested | Blocked | Untested | Blocked |
| Studio X1 peer in WASM | Pass | Pass | Pass | Pass | Pass | Pass |
| Android ARM64 app execution | Untested | Untested | Untested | Untested | Untested | Untested |
| All physical boards, displays, USB and speaker paths | Untested | Untested | Untested | Untested | Untested | Untested |

The deployed RAM row grades only complete checks under that quota. Shorter excerpts passed, including a short export and reopen. A full reference round trip without rebuilding the board image is **Blocked** on R166. The image with the saved project is a separate build. ARM subset runs do not constitute six full passes. The Waveshare M0 model ran the complete digital concert and stopped reopen. The trio ran short paths and alternate flash playback. See [R165](evidence/pi.txt) and [R166](evidence/trio.txt). The supplied Android app session used an x86-64 Android 9 emulator. R171 reran host JNI, rebuilt both native libraries and checked the supplied emulator exports and package signatures. No new Android OS session.

## Differences to carry forward

| Target | Check and effect | Evidence and capacity | Workaround and recovery | Owner and next verification |
|---|---|---|---|---|''')
md.extend(diffs)
md.append('''
## Musical evidence and release decision

[Common checks](evidence/common.txt) include cold start, split and kit, cross-panel edits, unplug with a held pedal, retry, Panic and recall. [Surface checks](evidence/views.txt), [Room](evidence/room.txt), [Studio](evidence/studio.txt), [Linux](evidence/linux.txt) and [APC assertions](R164/reference/replay.cpp) cover the 4 → 5 and 8 → 9 boundaries, 32 → 1 wrap, 24 → 3 seek, fixed overview, original held edits and stopped browse. No physical lamps or pixels were checked. [Loop comparison](evidence/compare.txt) matches the saved and undone laps. [Exchange](evidence/transfer.txt) took the actual x86-64 Android emulator save to the packaged ARMv6 binary under QEMU and back to host JNI. The resulting undo file equals the emulator's reopen save. The pinned project edit changed two of twelve sections, leaving graph, score and takes intact.

Offer all nine as **offline comparison candidates only**. Keep the hardware rollout on hold. Three short-take targets need writable media to claim the full one-second performance. Room's replay does more than its shared UI. No evidence is stale against the pinned baseline. Physical timing, sustained voices, USB power, screen-off behavior on a phone and deployment recovery remain open. No pin changes, device access or deployment. Keep the travel images installed. Never use a standalone Zero image for Delta.

[Reproduce](review/README.md) · [Checksums](artifacts.sha256) · [Source and handoff revisions](evidence/pins.txt)
''')
for item in ['R168/miniMIDI-Studio-Crossing.zip','R170/out/Crossing-x86_64.apk']:
    hashes.append(f'{digest(out/item)}  {item}')
(out/'artifacts.sha256').write_text('\n'.join(hashes)+'\n')
(out/'build-record.md').write_text('\n'.join(md))
html=(here/'template.in').read_text().replace('{{matrix}}','\n'.join(matrix)).replace('{{cards}}','\n'.join(cards))
(out/'index.html').write_text(html)
validate(out/'artifacts.sha256')
