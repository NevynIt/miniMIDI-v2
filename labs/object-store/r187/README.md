# R187 · Circuit desktop tree interchange

Python 3.10+ on Linux, standard library only. Use local disposable copies in a private directory. No audio, devices, network or companion files. Run from this directory.

```sh
python3 -B check.py                         # original synthetic Pack and hit
src=/tmp/minimidi-circuit
python3 -B check.py "$src"                  # both pinned vendor trees
python3 -B pack187.py "$src/Rhythm.zip" --browse
```

Search by path fragment such as `PCM/127_`, `GridFx` or `Sessions`. Blank lists all, :q finishes preview. Each line shows kind, bytes, seconds where decoded, SHA-256 prefix and exact JSON path. Omit --browse for the full inventory and token. A directory input must contain Tracks or Rhythm at its root, just like the ZIP.

## Preview a single change

In a fresh working directory containing this handoff, use the test generator for a muted replacement of Rhythm slot 127. The source remains available for undo. This changes every reference to that sample in the Pack.

```sh
python3 -B -c 'from check import hit; open("hit.wav","xb").write(hit(128000))'
edit=(python3 -B pack187.py /tmp/minimidi-circuit/Rhythm.zip --replace "Rhythm/00_Circuit Rhythm Factory Pack v1.0/PCM/127_Break 4.wav" hit.wav)
"${edit[@]}" --browse
# After reviewing, substitute the printed SHA256 and an unused destination
"${edit[@]}" --save ./new-tree --approve TOKEN
```

Omit --replace for a pure copy. Any change to the input file inventory or proposed output invalidates the consent token. No conversion, padding, trimming, insertion or resampling. The replacement needs the same frame count, canonical 44-byte header and format. The only permitted span is [44, file size) measured from zero. The test compares the result with the intended WAV and separately checks the original header. A stale AppleDouble sidecar remains byte-exact.

### Adapter for R191 and later desktop tools

```python
import pack187 as pack
base = pack.read(source)  # dict of archive-relative paths to immutable bytes, None for directories
before = base[path]
candidate = pack.patch(base, path, expected_sha256, [(offset, replacement_bytes)])
# Review exact spans and hashes with the user before the following call
pack.write(candidate, unused_destination)
```

Use a digest from the adapter's validated input. Spans are ordered, non-overlapping and fixed-length. File semantics belong to that adapter. Use pack.replace(base, path, wav_bytes) for PCM. Retain base and the approved span list outside the SD tree for reversible edits. The low-level writer expects a complete tree including parents as returned by read. It validates paths before creating an exclusive root, writes new files only and compares every byte on reread. Unknown safe files, directories and Mac metadata survive. Symlinks, special files, traversal, case/Unicode aliases and duplicate paths fail closed. Use a stable parent free of concurrent writers. Failed exports may leave an incomplete new directory. Discard it and retry elsewhere. No transactional filesystem, ZIP container, permission, timestamp or power-loss guarantee. Desktop limits are 256 MiB input and expanded file content, 8192 entries and 16 components. ZIP metadata and in-memory copies add overhead. Use trusted local archives.

## Measured from the pinned downloads

Obtain Novation's [Tracks ZIP](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm ZIP](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) locally under the names in inputs.sha256. Tests verify both hashes before and after. No vendor redistribution permission assumed. The package includes only measurements, original scripts and synthetic generators under the repository MIT license. Python libraries come from the user's installation.

[Tracks manifest](Tracks.zip.json) and [Rhythm manifest](Rhythm.zip.json) give each file's path, bytes, SHA-256, class, numeric suffix-independent slot and PCM data where present. [Test log](results.txt) records replacement spans and hashes. All ranges below are inclusive, decimal and gapless in these fixtures.

| Pack path | Sessions | Patches | PCM | Frames | Seconds | meta bytes |
|---|---|---|---|---:|---:|---|
| Tracks/00_Circuit Tracks Factory Pack | 00–15 | 00–15 | 00–63 | 2266153 | 47.212 | 00 00 |
| Tracks/01_DLR  Sofa Sound | 00–06 | 00–05 | 00–63 | 1420994 | 29.604 | 00 01 |
| Tracks/02_Shadow Child | 00–07 | 00–09 | 00–63 | 1536468 | 32.010 | 00 00 |
| Rhythm/00_Circuit Rhythm Factory Pack v1.0 | 00–15 | absent | 00–127 | 10652165 | 221.920 | 00 18 |

- High confidence for these bytes only. Preserve both spaces in `01_DLR  Sofa Sound`. Filenames begin with a zero-padded decimal slot and underscore. Numeric order matters above 99. Never compact gaps. Sessions/NN_name.ncs includes names such as 00_SESSION.ncs. All 31 Tracks headers at [0,12) are 555345520c74020001000000 and all 16 Rhythm headers 525553458494020000000000. The little-endian word at 4 equals total bytes (160780 or 169092). No firmware inference from offset 8.
- Patches/NN_PATCHBANK.cpb has 30 files of 3924 bytes plus DLR 05 at 1876 and Shadow Child 09 at 340. Lengths fit 340 + 512 × (n−1) for n=8,4,1 respectively. This is a layout hypothesis only. Never expand banks or infer occupancy from zeros.
- meta/00_META.ncm is two bytes at [0,2). Meanings unknown. Rhythm GridFx/00_GRIDFX.ncg is 112 bytes with prefix 00 07 00 00 00 00 00 00. Preserve the full opaque file. Novation describes generated metadata and optional default Grid FX.
- All 320 PCM/NN_name.wav files have RIFF size at 4, PCM tag 1 at 20, mono at 22, 48000 Hz at 24, 96000 bytes/s at 28, alignment 2 at 32, depth 16 at 34 and payload length at 40. Little-endian signed samples begin at 44. Python wave independently checked these streams.
- Tracks 258 native + 106 Mac files, Rhythm 146 native + 4 Mac. Three .DS_Store and 107 AppleDouble files total. Implicit ZIP parents become directories. Both unchanged exports and four independent last-slot replacements passed exact tree equality. Timing in results.txt covers full archive checks including multiple writes and rereads. RSS is cumulative process peak.

## Published limits and uncertainty

[Tracks data guide](https://userguides.novationmusic.com/hc/en-gb/articles/26207162875922-Managing-your-data-on-the-Circuit-Tracks) and [Rhythm specs](https://us.novationmusic.com/products/circuit-rhythm) describe one internal Pack plus 31 SD Packs and 64 projects per Pack. Tracks has 128 synth patches and 64 samples, Rhythm 128 samples. The edit policy assumes SD prefixes 00–30. Preserve unfamiliar trees unchanged.

[Tracks SD instructions](https://support.novationmusic.com/hc/en-gb/articles/360019663719-Manually-setting-up-Circuit-Tracks-SD-card-packs) give the older 60 s Pack limit and 196.6 s from firmware 1.1.5 with 98.3 s per sample. Edits check the latter profile. All supplied Tracks totals fit either. [Rhythm SD instructions](https://support.novationmusic.com/hc/en-gb/articles/4402771846930-Manually-setting-up-Circuit-Rhythm-SD-card-packs) specify 228 s total and 30 s individually. Product specs say 32 s per pad. Use 30 s until verified. The v1.0 folder label cannot establish installed firmware. No additional firmware dumps tested.

R187 covers storage for replay 6 and refusal paths for 5. R193 can use the offsets for check 4. No shared engine changes or target builds. This proves byte preservation and PCM structure only. Musical mapping, device acceptance and audio fidelity remain untested. Later compare one same-length slot replacement with a Components export and a separate device save on known firmware. Diff Sessions, meta, GridFx and PCM before attempting wider edits.
