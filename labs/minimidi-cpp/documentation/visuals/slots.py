"""Generate a fixed-storage comparison from the maintained C++ implementation."""
from pathlib import Path
import subprocess
import tempfile


def comparison():
    with tempfile.TemporaryDirectory() as work:
        exe = Path(work) / 'slots'
        subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-Iinclude',
                        Path(__file__).with_suffix('.cpp'), '-o', exe], check=True)
        trace = subprocess.check_output([exe], text=True)

    def cell(block, current):
        offset = block - current
        label = 'now' if not offset else f'{offset:+d}'.replace('-', '−')
        return f'<td>Block {block} <span>({label})</span></td>'

    rows = []
    for line in trace.splitlines():
        slot, before, after = map(int, line.split())
        rows.append(f'<tr><th scope="row">{slot}</th>{cell(before, 5)}{cell(after, 6)}</tr>')
    return f"""<figure>
<table>
<caption>Only slot 0 changes blocks on a successful move</caption>
<thead><tr><th scope="col">Slot</th><th scope="col">At block 5</th><th scope="col">At block 6</th></tr></thead>
<tbody>{''.join(rows)}</tbody>
</table>
<figcaption>Each row is one place in memory. Read across to compare the same slot. The signs in parentheses show how many blocks earlier (−) or later (+) the sound is relative to now.</figcaption>
</figure>
<p>Follow slot 6 across the table. The sound you prepared one block ahead becomes
current without moving. In slot 0, block 0 drops out of history. The track clears
that slot for block 8, two blocks ahead of the new position.</p>
<p><strong>What if a recorder still holds block 0?</strong> The owner’s call to
<code>advance(6)</code> returns false. The track stays at block 5 and every slot
keeps its contents. The right column applies only after a successful advance.</p>"""
