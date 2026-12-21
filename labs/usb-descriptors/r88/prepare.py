"""Generate the Solo USB tree from the same Studio export and pin the signal tables."""

import json, math
from pathlib import Path

out = Path("build/r88")
full = json.loads(Path("build/studio/profile.json").read_text())
assert full["channels"] == 2 and full["midiPorts"] == 2 and not full["errors"]


def split(data):
    while data:
        n = data[0]
        assert 2 <= n <= len(data)
        yield data[:n]
        data = data[n:]


# Reuse the Studio clock controls, terminal IDs and endpoint assignments.
# Remove playback and feedback, then renumber the interfaces that follow.
studio = list(split(full["config"]))
config = studio[0].copy()
config[4] = 7
ac = [d.copy() for d in studio[1:8]]
assert [len(d) for d in ac] == [8, 9, 9, 8, 17, 12, 17]
ac.pop()  # omit PC to board terminal
ac[0][3] = 2
ac[2][6] = sum(len(d) for d in ac[2:])
ac[3][4] = 5  # fixed, synchronized to USB SOF
ac[4][8] = 1
stream = [d.copy() for d in studio[9:15]]
assert [len(d) for d in stream] == [9, 9, 16, 6, 7, 8]
stream[2][10] = 1
stream[4][3:5] = [13, 96]  # 48 signed 16-bit samples, synchronous IN
audio = sum(ac + stream, [])
assert len(audio) == 118
cdc_start, midi_start = [i for i, d in enumerate(studio) if d[1] == 11][1:]
cdc = [d.copy() for d in studio[cdc_start:midi_start]]
for d in cdc:
    if d[1] in (4, 11):
        d[2] -= 1
    if d[1:3] == [36, 1]:
        d[4] -= 1
    if d[1:3] == [36, 6]:
        d[3:] = [2, 3]
# One embedded destination on EP05 OUT. No computer-facing source or second cable.
midi = [
    [8, 11, 4, 2, 1, 1, 0, 8],
    [9, 4, 4, 0, 0, 1, 1, 0, 8],
    [9, 36, 1, 0, 1, 9, 0, 1, 5],
    [9, 4, 5, 0, 1, 1, 3, 0, 8],
    [7, 36, 1, 0, 1, 36, 0],
    [6, 36, 2, 1, 1, 9],
    [9, 36, 3, 2, 2, 1, 1, 1, 9],
    [9, 5, 5, 2, 64, 0, 0, 0, 0],
    [5, 37, 1, 1, 1],
]
msc = [d.copy() for d in studio[-3:]]
assert msc[0][2] == 7
msc[0][2] = 6
msc[0][8] = 10
tree = config + audio + sum(cdc + midi + msc, [])
tree[2:4] = len(tree).to_bytes(2, "little")
device = full["device"].copy()
device[10] = 0x88
names = [
    "",
    "miniMIDI",
    "miniMIDI Solo",
    "",
    "Solo mono",
    "Soft Keys",
    "",
    "Solo console",
    "Solo MIDI",
    "Soft Keys",
    "Solo drive",
]


def cpp(arr):
    return ",".join(map(str, arr))


(out / "solo_desc.hpp").write_text(f"""#pragma once
#include <stdint.h>
namespace solo_usb {{
static constexpr uint8_t device[]={{{cpp(device)}}};
static constexpr uint8_t config[]={{{cpp(tree)}}};
static constexpr const char* names[]={{{cpp(map(json.dumps,names))}}};
}}
""")
(out / "solo.json").write_text(
    json.dumps(dict(device=device, config=tree, strings=names))
)
(out / "compact.inc").write_text(
    cpp(round(0.9 * 32768 * math.sin(math.tau * i / 256)) for i in range(256))
)
(out / "pitch.inc").write_text(
    cpp(round((2**32) * 440 * 2 ** ((i - 69) / 12) / 48000) for i in range(128))
)
(out / "sine.inc").write_bytes(Path("build/ensemble-pack/sine.inc").read_bytes())


def once(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


page = Path("build/studio/START.HTM").read_text()
page = once(
    page,
    '<button id="plug">Connect Pico</button>',
    '<button id="plug">Connect Pico</button><button id="solo88" hidden>Switch to Solo</button>',
)
page = once(
    page,
    '$("plug").hidden = sim;',
    """$("plug").hidden = sim;
    $("solo88").hidden = !s || sim;""",
)
page = once(
    page,
    "  async function connect() {",
    """  $("solo88").onclick = async () => {
    const c=session;
    if (!c || c.sim || c.closing) return;
    if (!confirm("Reboot into Solo? Save your project first. Unsaved changes will be lost.")) return;
    clearInterval(c.timer);
    try {
      await send("profile solo");
      await disconnect(c);
      $("linkState").textContent="Open START.HTM on the new SOLO drive.";
    } catch (e) { await disconnect(c); report(e.message); }
  };
  async function connect() {""",
)
(out / "studio").mkdir(exist_ok=True)
(out / "studio/START.HTM").write_text(page)
