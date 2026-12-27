# R188 · Circuit Tracks sessions

Desktop Python 3.11+, standard library. Read one immutable file from a Pack. R187 owns tree assembly. For R191 and R192 use zero-based file order and keep the original bytes with the field diff.

```python
from tracks import Session
s = Session(original_bytes)
p = s.pattern(0, 0)
active = [n for i,n in enumerate(p['steps'][1]['slots'])
          if p['steps'][1]['mask'] & (1 << i)]
out, diff = s.preview(**{'0.0.1.0.pitch': 57})
assert Session(out).edit(**{d['field']:d['old'] for d in diff}) == original_bytes
```

For the first factory session the change is raw 55 → 57 at byte 772. The reader decodes all slots, including inactive remnants. Use masks, never pitch or velocity alone. Index 0 is the first step. Pass only the desired fields. No implicit activation, quantization, clearing or repair. A changed hit mask may also need velocity, and a new pitched note needs an active mask and intentional gate and velocity. Disclose that in preview. Keep any unsupported part with the source. Save a new tree only after approval. No companion file goes on the card.

## Run locally

```sh
python3 check.py
python3 cli_test.py
python3 -c 'from check import synthetic; open("paper.ncs","xb").write(synthetic())'
python3 tracks.py paper.ncs --pattern 0 0 --set 0.0.0.0.pitch=64
# Repeat with --write new.ncs --approve OUTPUT_SHA256 from the preview.
python3 check.py /tmp/minimidi-circuit/Tracks.zip > trial.csv
cmp trial.csv evidence.csv
```

The staged handoff also includes paper.ncs. It is an original synthetic parser fixture with opaque sentinels, unsuitable for hardware. The CLI shows a 32-cell preview of the requested pattern. It opens only a new destination. Keep the approved hash tied to the input and diff. Invalid magic, declared size, actual length and edits raise ValueError. Unfamiliar header, timing, masks or settings give issues and disable edits. Exact replay remains possible for recognized envelopes. Unknown values inside individual slots remain raw. This is a conservative structural check, not a firmware validator.

## Evidence

Read the [Novation setup article](https://support.novationmusic.com/hc/en-gb/articles/360019663719-Manually-setting-up-Circuit-Tracks-SD-card-packs) and obtain the [Tracks ZIP](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) locally. SHA256 `2b58c7c4e4b1190a2c30ad9205143390ed671bae8fadd1ad0f6907b6d545e898`. No redistribution rights assumed for vendor content. No Pack files in this handoff.

Layout adapted from Namir Sayed-Ahmad Baraza's MIT [circuit-tracks-tools parser](https://github.com/namirsab/circuit-tracks-tools/blob/f064cee7fd9ba755ed768b152a7734ef7e9b114a/src/circuit_tracks/ncs_parser.py) and [unofficial NCS notes](https://github.com/namirsab/circuit-tracks-tools/blob/f064cee7fd9ba755ed768b152a7734ef7e9b114a/docs/ncs-format.md). See TOOLS-LICENSE. No upstream assets needed. For the differential run unpack that commit locally and append its root directory to the ZIP check command. The test verifies parser SHA256 before importing it. It compares all step and setting fields and verifies upstream parse/serialize on every original and 11 controlled variants. Both implementations share hypotheses.

[evidence.csv](evidence.csv) first table records each archive-relative file and its replay, second table isolates edits to Tracks/00_Circuit Tracks Factory Pack/Sessions/00_SESSION.ncs. Each edited hash starts from the original. The first table's edit is tempo +1 at offset 52. All 31 × 160780 bytes replayed exactly, all 42 edits matched independent one-byte expectations and reversed exactly. Excluded 16 AppleDouble entries outside Tracks/. On this host the archive check took 0.027 s without oracle, peak RSS 24704 KiB including Python and ZIP hashing. With oracle about 0.48 s. No DSP, playback or devices.

## Map and uncertainty

All offsets decimal from zero except explicit hex. Sizes in bytes. High confidence for locations and raw agreement across 1,984 patterns and 63,488 steps. Musical meanings below are working interpretations.

| Location | Interpretation |
|---|---|
| 0..51 | USER, LE32 size, two LE32 header words, 32 name bytes at 16, four opaque bytes |
| 52..55 | tempo 40–240, swing 20–80, swingRate raw 0–35, opaque byte. Do not copy a fifth timing byte over scene 0 |
| 56..739 | 16 scenes × 40, each 8 header then eight 4-byte chains. State at 696, scene chain 704, eight track chains 708. First two chain bytes likely inclusive start/end. Read only |
| Track.pattern | Eight patterns per track. Settings S for block i=8t+p. Synth 0–15 uses 0x664+3240i. Drum 16–47 uses 0xcdf4+1704(i−16). MIDI 48–63 uses 0x1a5fc+3240(i−48) |
| S..S+39 | end, start (inclusive 0–31), rate 0–7, direction 0–3, then 36 opaque bytes. Direction likely forward/reverse/pendulum/random. Only 0 observed |
| Synth and MIDI | S−896 + 28×step. mask, probability 0–7, two opaque bytes, six 4-byte slots at +4. pitch raw, gate (low seven bits likely sixths of step, high bit proposed tie), delay 0–5, velocity. Do not assume the proposed octave subtraction applies to all tracks |
| Drums | 16 opaque bytes at S−144, then four rows of 32 at S−128. velocity, probability, sample (255 default, 0–63 candidate flip), hits (six-bit micro-trigger mask). Zero mask rests |
| S+40 onward | gap(t,p) gives offset and raw bytes before next step region. Possible automation in 192-byte groups. 2304 bytes melodic, 1520 drums except block 47 has 1544. Do not infer pan truncation, time scaling or ownership from stride |
| 0x26cfc..0x2740b | Opaque tail for R196. Proposed patches at 0x26d14 and 0x26e68, 340 each. Mixer and FX require independent checks |

Dotted keys use t.p.setting, t.p.step.mask or probability, t.p.step.slot.pitch/gate/delay/velocity or t.p.step.velocity/probability/sample/hits for drums. Top-level tempo, swing and swingRate. See field() for exact offsets. Gate low bits over 96 and pitch over 127 are protected.

**Counterexamples.** The alleged final padding at 0x27024 has 23,871 nonzero bytes across 24 sessions and seven distinct region hashes including all-zero. The same 24 have nonzero reserved settings bytes in every block (1,536 blocks). No claim about their purpose. Factory 11_SESSION.ncs offset 14072 is active raw pitch 128 (0.4.13.1), outside the alleged range. Preserve it. No normalization.

**Next comparisons.** Use the 11 independent variants in the second table, starting with pitch, gate, delay and hits. In a separately authorized trial compare against one matching edit per copy in Components, including an untouched re-save control. Record version and full diff before any device trial. Check trigger times, note octave, tie, sample reference and whether opaque bytes change. ZIP firmware provenance unknown. No device acceptance or audible equivalence established. All nine eventual consumers of Tracks import need shared checks 3 (step positions), 4 (render) and 6 (lossless exchange). No common engine changes here.
