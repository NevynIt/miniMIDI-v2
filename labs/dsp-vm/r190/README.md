# R190 · Tracks patch banks

Open [Patch lens](lens.html) locally. Choose a slot and field to see its raw value and absolute byte address. Starts with a synthetic three-slot bank containing an opaque middle record. No network, sound or file writes.

## R191 exchange contract

Use immutable file bytes from the original preview. Retain the archive-relative path exactly, including double spaces. Compare its SHA-256 with the preview before applying edits. The tree owner must reject duplicate or unsafe paths and save only a new tree. No CPB rebuild, metadata file or ZIP repack by this adapter.

```python
import bank
path = 'Tracks/00_Circuit Tracks Factory Pack/Patches/00_PATCHBANK.cpb'
assert bank.index(path) == 0
assert bank.digest(original) == '955027fb1f473d6b8fdaa38a726ba33ff17ae50796eb0c02327cae5dc29e1c5d'
rows = bank.inspect(original)
assert bank.decode(rows[7])['filter.cutoff'] == 43
preview = bank.edit(original, 7, 64, 43, 42)
assert bank.edit(preview, 7, 64, 42, 43) == original
```

Only [3648,3649) changes here. [banks.csv](banks.csv) gives every input SHA-256 and length plus the corresponding last-record cutoff trial, raw values and expected output digest. Preserve the original and before/after tuple for Undo. Treat ValueError as a refusal to edit, keeping opaque data. Inspection tests length only. Authorize edits only for identified banks. A same-length foreign file or truncation exactly at an earlier record end cannot be detected from shape alone.

**High confidence for these downloads.** 32 Tracks files, zero Rhythm CPBs excluding AppleDouble. 30 × 3924 bytes, DLR bank 05 ends at 1876 and Shadow Child bank 09 at 340. Pack counts 128, 44 and 73. All 245 records have printable 16-byte names and seven-bit payloads, with 216 distinct records. Never deduplicate or compact. Each record occupies [512s,512s+340) for zero-based slot s. All 213 intervening 172-byte spans contain FF throughout. Keep their exact bytes even when different. No final gap. Missing banks and missing tail slots remain absent. Sparse interior slots and nonuniform gaps tested synthetically only. Neither zeros nor FF establish vacancy. A candidate logical program index is 8 × decimal bank number + slot, pending device confirmation.

## R194 parameter map

[Novation Tracks Programmer’s Reference v1.01, pp. 17–23](https://fael-downloads-prod.focusrite.com/customer/prod/s3fs-public/downloads/Circuit%20Tracks%20Programmer%27s%20Reference%20Guide%20v1.01.pdf#page=17) describes the SysEx payload. Applying it to SD records is a hypothesis strongly supported by all 300 scalar range checks per record. [fields.json](fields.json) gives relative offset → local label, raw minimum, raw maximum. [ranges.csv](ranges.csv) gives measured extrema and cardinalities for all 340 offsets. No third-party code or Pack content bundled.

| Inclusive bytes | Candidate controls |
|---|---|
| 0–31 | Name 0–15, category and genre 16–17, protected remainder |
| 32–53 | Voice mode and glide, octave, two oscillators at 36 and 45 |
| 54–68 | Mixer, then filter at 60 with cutoff 64 and resonance 66 |
| 69–83 | Three five-byte envelopes, ADSR preceded by velocity or third envelope delay |
| 84–99 | Two LFOs. Flags 91 and 99 decoded read-only, bits 6–7 untouched |
| 100–123 | Distortion, chorus and EQ, with reserved holes protected |
| 124–203 | 20 routes of two sources, depth and destination |
| 204–339 | Eight macros at 204 + 17m. Position followed by four destination/start/end/depth groups. Last depth at 339 |

Keep raw codes. Macro position corresponds to CC80–87 and depth uses raw minus 64. Destination IDs are selectors, never direct byte offsets. Preserve reversed ranges and inactive-looking routes. Wave identities, physical scaling, modulation curves, interpolation, DSP topology and audible match need independent checks. No specific firmware version established. Later compare single-control Components exports for oscillator wave, cutoff, envelope release, macro 1 position and macro 8 depth D separately. Compare the entire tree, then read back the same bank and audition on an authorized device before claiming acceptance.

## Reproduce

Obtain [Tracks](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) privately as Tracks.zip and Rhythm.zip. Run `python3 -B check.py /tmp/minimidi-circuit` here. SHA-256 pins in check.py. Without Packs run `python3 -B check.py --synthetic`. Regenerate with `python3 -B view.py`, then `node browser.cjs` with local Playwright Chromium.

73,500 independent targeted edits and reversals passed with exact outside-span comparisons. Malformed lengths, stale and invalid writes, protected fields, missing slots and unfamiliar records refused. Muted offline Chromium verified selection and malformed-file clearing. One host run averaged 15.93 µs per edit over 1000 calls with 11,107 traced peak bytes for one edit excluding input. Keep preparation outside audio blocks. No hardware, rendering or generic runtime change. All nine eventual consumers should replay Play, Render and Exchange (2, 4, 6), preserving program references, checking macro sound separately and comparing new trees after restart.
