# R189 • Circuit Rhythm session inspector

Desktop research only, Python 3.11+, standard library. No device, media, playback, firmware compatibility or audible fidelity claim. The HTML inspector expands all 64 blocks locally without network or sound. The synthetic session exercises offsets and arbitrary unknown bytes. Never install it.

## Try a copy

From the staged folder open inspect.html or run these commands. For a real session substitute a local copy. No archive extraction or writing by this tool.

```sh
python3 rhythm.py synthetic.ncs --inspect local.html
python3 rhythm.py synthetic.ncs --edit flip 42 0 0
# Review the raw before/after, offset and hash. Only then substitute the result hash.
python3 rhythm.py synthetic.ncs --edit flip 42 0 0 --accept RESULT_HASH --new revised.ncs
```

Fields are tempo, swing, mask, velocity and flip. Arguments are value, block, step, all decimal and zero-based. Timing ignores block and step. Without --edit this copies unchanged. Output creation is exclusive. Reverse by supplying the old value and reviewing the new hash against the original. R187 can call read(bytes), encode(bytes) and preview(bytes, field, value, block, step) returning new bytes and a change record. Keep the immutable original and archive-relative path, validate the hash, assemble a fresh tree only after review. No sidecars needed on the instrument.

## Findings

Evidence covers only the linked factory releases, Rhythm Factory Pack v1.0 and three Tracks folders. Firmware versions unknown. Offsets from zero, lengths in bytes. Rhythm.jsonl and Tracks.jsonl give each path, SHA256, size and raw probes. Rhythm adds all 80 independent one-byte edits with forward and reverse checks. results.txt records archive hashes, timing and peak process RSS.

* Strong structural evidence. All 16 Rhythm RUSE files measure 169092, all 31 Tracks USER files 160780. Little-endian size at 4 spans four bytes. Both show plausible name bytes at 16–47 and tempo, swing, sync candidates at 52–54. DN 1 gives 85, 52, 3. Timing ranges and meanings come from the unofficial Tracks hypothesis. All 752 potential scene headers at 56 + 40s for s 0–15 fit flag 0/1 and seven zero bytes. Keep bytes 696–739 opaque. These are shared landmarks, not a transferable prefix.
* Rhythm blocks start at 740 + 2600b. At +256 the signature [15/30/31,0,3/5/7,0] matches 1024/1024, then fails all 16 next probes. Tracks matches 0/1922 in-bounds probes. Conversely the second byte of each of 32 putative Tracks 28-byte steps from 740 is 7 in 957/992 vs 0/992 Rhythm. Never transpose the Tracks stride. Candidate settings cover 40 bytes, followed by 2304 opaque bytes, possibly automation. End index and rate plausible. Start and direction invariant. Block-to-lane order unverified.
* Each Rhythm block begins with 32 eight-byte records. DN 1 starts 48 06 01 60 07 ff 00 00 hex. Tentative roles in order are pitch, gate, six-bit micro-hit mask, velocity, probability, sample flip, two unknowns. Across 32768 records mask and velocity are nonzero together 4507 times, 139 masks have several bits set. All 1974 non-255 flips coincide with these hits and span 0–126 within 128 PCM filenames. 255 likely inherits the default. Pitch alone would overcount by 51. No hit creation, clearing or interpretation of zero-filled space. Writer restricts step edits to recognized active records. Unfamiliar revision words outside observed sets permit replay only. Plausible unknown variants may still pass these checks.
* Tail starts 167140, length 1952. Candidate default slots at tail +8+i and +50+41i agree in 107/128 lane pairs but only seven complete projects. Could represent different playback or selection state. Never rewrite either. Last two bytes vary and repeat across distinct projects. Integrity rules unknown.
* The 112-byte GridFx file shared no contiguous eight-byte window containing at least four distinct values with any session. This weak negative test cannot exclude short IDs, indices or implicit pack scope. Grid FX bindings remain unknown. Preserve the file and tail exactly.

## Repeat and qualify

Acquire [Rhythm](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) and [Tracks](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) directly as Rhythm.zip and Tracks.zip. Check against results.txt. No vendor content included or redistribution permission assumed. Original implementation and synthetic fixture under the lab MIT licence. [Unofficial Tracks notes](https://github.com/namirsab/circuit-tracks-tools/blob/main/docs/ncs-format.md) informed comparative offsets, no source code reused.

Run from a fresh output directory with `python3 -B /path/to/verify.py /path/to/zip-folder`. Tests include malformed length, foreign magic, unknown header, boundary and invalid edits, byte equality, exact allowed spans and reversal. Shared check 6 covers software exchange only. Checks 2–4 still need musical verification. No changes inside DSP or to other targets.

For later authorized Components/device comparisons record firmware and duplicate baseline exports first. Change just one default sample without a trigger, then separately flip step 1 to PCM 00 and 127 and clear inheritance. Compare both tail arrays. Move one micro-hit, change velocity, resize one pattern, then repeat on lane 2 and pattern 2 independently to map stride order. Change just one Grid FX assignment and compare both NCS and NCG. Check trailer drift, device reopen and actual timing before enabling musical export.
