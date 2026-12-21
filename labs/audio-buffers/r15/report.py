"""Build the small standalone queue comparison from the numeric run logs."""

import csv
import json
from pathlib import Path

from fixtures import expect

HERE = Path(__file__).resolve().parent
WEB = HERE.parent / "web"


def read(work, name):
    with (work / name).open() as f:
        return list(csv.DictReader(f))


def seam(case, events):
    points = [
        r for r in events if r["case"] == case and 29990 <= int(r["window"]) < 30050
    ]
    expect(len(points) == 60, "missing seam data")
    return points


def plot(points, summary, stats, space):
    depth = int(summary["depth"])

    def curve(column, color):
        coords = " ".join(
            f"H{50+14*i} V{int(208-176*int(r[column])/depth)}"
            for i, r in enumerate(points)
        )
        return f'<path fill="none" stroke="{color}" stroke-width="3" d="M50 {208-176*int(points[0][column])/depth:g}{coords} H890"/>'

    ticks = "".join(
        f'<path d="M{x} 32V229" stroke="#43534e"/><text x="{x}" y="253" text-anchor="middle">{ms}</text>'
        for ms, x in zip(
            ("−100", "0", "+100", "+200", "+300", "+400", "+500"), range(50, 891, 140)
        )
    )
    gaps = "".join(
        f'<rect x="{50+i*14}" y="215" width="13" height="9" fill="#ff856f"/>'
        for i, r in enumerate(points)
        if int(r["different_frames"])
    )
    return f"""
    <section class="view d{depth}">
      <div class="key"><b>Ready to read</b><i>Waiting to write</i><em>Changed output</em></div>
      <svg viewBox="0 0 935 270" role="img" aria-label="{depth} pages per queue. The write queue peaked at {summary['write_high_pages']}. The minimum main read supply was {summary['min_main_ready']} pages.">
        <rect x="78" y="32" width="350" height="176" fill="#35443f"/>
        <g fill="#c6d6d1" font-size="16"><text x="12" y="40">{depth}</text><text x="12" y="208">0</text>
          {ticks}<text x="201" y="21">Loop wraps</text>
        </g><path d="M190 13V229" stroke="white" stroke-dasharray="4,4"/>
        {curve("main_ready","#bafa86")}{curve("writes_pending","#7ec5ff")}{gaps}
      </svg>
      <div class="caption">Milliseconds from the five-minute wrap · shaded interval shows the added 250 ms pause</div>
      <dl>
        <div><dt>Working bytes¹</dt><dd>{int(space["subtotal_bytes"]):,}</dd></div>
        <div><dt>Prefill</dt><dd>{int(summary["prefill_us"])/1000:.2f} ms</dd></div>
        <div><dt>Writes dropped</dt><dd>{summary["dropped"]}</dd></div>
        <div><dt>Frames changed²</dt><dd>{int(stats["wrong_out_frames"]):,}</dd></div>
      </dl>
    </section>"""


def document(work):
    events = read(work, "events.csv")
    clocks = {r["case"]: r for r in read(work, "timing.csv")}
    takes = {r["case"]: r for r in read(work, "takes.csv")}
    space = {r["depth"]: r for r in read(work, "space.csv") if r["head"] == "reverse"}
    envelope = read(work, "envelope.csv")
    cases = ("loop-stall", "loop-deep")
    graphs = "".join(
        plot(seam(k, events), clocks[k], takes[k], space[clocks[k]["depth"]])
        for k in cases
    )
    misses = [[int(r["miss_mask"]) for r in seam(k, events)] for k in cases]
    score = read(HERE.parent / "docs/results", "score.csv")
    keys = [int(r["key"]) for r in score if int(r["status"]) == 144][:12]
    script = (WEB / "sound.js").read_text()
    script += f"\nconst misses = {json.dumps(misses)}, keys = {json.dumps(keys)};\n"
    script += (HERE / "preview.js").read_text()
    matrix = ""
    for d, entry in space.items():
        subset = [
            r
            for r in envelope
            if r["case"] == "pause" and r["head"] == "reverse" and r["depth"] == d
        ]
        expect(
            [int(r["stall_us"]) // 1000 for r in subset] == [0, 20, 50, 100, 250, 500],
            "pause grid",
        )
        matrix += f'<tr><th>{d}</th><td>{int(entry["subtotal_bytes"]):,}</td>'
        for r in subset:
            matrix += (
                '<td class="ok">10</td>'
                if r["clean_of_10"] == "10"
                else '<td class="miss">0</td>'
            )
        matrix += "</tr>"
    return (
        """<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:,">
<title>Five minutes around the tape · miniMIDI R15</title>
<style>
*{box-sizing:border-box}body{max-width:980px;margin:auto;padding:0 3vw 48px;background:#f6f5ee;color:#192923;font:16px/1.5 system-ui,sans-serif}
.key,dl{display:flex;align-items:center}
.division{border-left:1px solid #bdc5bb;padding-left:16px}.report{margin-top:24px;font:13px monospace}
.caption,dt{font:13px/1.4 monospace}h1{font-size:clamp(34px,6vw,60px);letter-spacing:-.055em;line-height:1.04;margin:14px 0}
p{max-width:78ch;margin:12px 0 22px;color:#445551}h2{font-size:24px;letter-spacing:-.04em;margin:28px 0 8px}
article{background:#14231e;border-radius:20px;padding:24px;color:#f6fff8}input{position:absolute;opacity:0}
label{cursor:pointer;display:inline-block;font-size:15px;font-weight:650;border:1px solid #778f83;border-radius:8px;padding:8px 18px;margin:0 5px 16px 0}
input:checked+label{background:#bafa86;color:#16221f;border-color:#bafa86}input:focus-visible+label{outline:3px solid #7ec5ff;outline-offset:3px}
.view{display:none}#q8:checked~.d8,#q32:checked~.d32{display:block}
.key{gap:22px;border-top:1px solid #374b42;padding:16px 0 10px;flex-wrap:wrap}
.key>*{font:14px monospace}.key>*:before{content:"";display:inline-block;width:10px;height:10px;background:currentColor;margin-right:7px}
b{color:#bafa86}i{color:#7ec5ff}em{color:#ff856f}article svg{display:block;width:100%;font-family:monospace}
.caption{color:#afc7bc;text-align:center}dl{gap:18px;flex-wrap:wrap;justify-content:space-between;margin:20px 0 0}
dt{color:#afc7bc}dd{margin:0;font-size:clamp(21px,3vw,30px);letter-spacing:-.03em}
.table{overflow:auto}table{width:100%;border-spacing:4px;text-align:right;font:14px monospace;white-space:nowrap}th,td{padding:9px}
.ok,.miss{text-align:center;border-radius:5px}.ok{background:#c9e8d5}.miss{background:#f0d8cf}
small{font-size:13px;color:#51665a}strong{color:#153b2a}
@media(max-width:600px){article{padding:15px}.caption,dt{font-size:11px}.key{gap:10px}.key>*{font-size:11px}dl div{width:45%}label{padding:8px 12px}th,td{padding:6px}}
"""
        + (WEB / "sound.css").read_text()
        + """</style>
<body>
<header class="lab-header">
"""
        + (WEB / "header.html").read_text()
        + """</header>
<main>
<div class="report">R15 · OFFLINE SIMULATION</div>
<h1>Five minutes around the tape</h1>
<p>Keep recording while a second head plays backwards. Just before the first wrap, one write takes 252 ms instead of 2 ms. Switch queue depths to see how much of the pause the tape can absorb.</p>
<article aria-label="Queue depth per read head and writer">
<input id="q8" type="radio" name="depth" checked><label for="q8">8 pages</label>
<input id="q32" type="radio" name="depth"><label for="q32">32 pages</label>
"""
        + graphs
        + """
</article>
<p><small>¹ Includes page buffers, six working PCM blocks, controls and CRC table. Allow extra space for firmware and the storage driver. ² Total stereo frames with a different monitor sample over 601 seconds. The chart shows 600 ms around the first wrap.</small></p>
<h2>One stall can come back twice</h2>
<p>At eight pages, the write queue fills first. A read misses its deadline 10 ms after the wrap. Later the reverse head finds the previous generation near <strong>449.84 s</strong>. The main head finds it near <strong>599.99 s</strong>. Both reject it. With 32 pages the output matches the reference for the whole run.</p>
<h2>How much room to leave</h2>
<p>Passing R13 traces out of ten for a forward writer plus a reverse head. Each page covers 10 ms. The columns vary the extra pause on a single write. Each replay spans 61 seconds of a 30-second tape.</p>
<div class="table"><table><thead><tr><th>Pages</th><th>Bytes¹</th><th>0 ms</th><th>20</th><th>50</th><th>100</th><th>250</th><th>500</th></tr></thead>
<tbody>"""
        + matrix
        + """</tbody></table></div>
<h2>A queue buys time</h2>
<p>At 7.79 ms per write, seven of ten traces completed 61 seconds without a fault. Only three stayed clean through 601 seconds on the same tape. With a five-minute tape, two passed. Leave time for the reads, writes and other work on every turn.</p>
<small>48 kHz stereo · PCM16 · 32 frames per DSP call · 2,048 bytes per storage request. Measured R13 read durations replayed in order. All writes and stalls are modeled. The preview maps the logged misses onto the first twelve Switchback notes. The original simulation used no card, audio device or sound library.</small>
</main>
<script>"""
        + script
        + """</script>
</body>
</html>
"""
    )
