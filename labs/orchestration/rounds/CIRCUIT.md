# Circuit interchange research

Jill authorized R187–R199 only. Use existing dedicated owners, Astra low, four concurrent offline claims maximum. No hardware, physical media, authenticated services, other agents, push or unrelated builds. Publish demos through the existing hosted Labs as requested by Jill. Read primary docs/one-minimidi.md, your lab brief and primary rounds.py show ID. Preserve unrelated edits. Commit locally and stage reusable source, tests, findings and demos in /mnt/data/Circuit/RNNN. Record commit, paths, tested coverage and open questions via primary ledger then stop. Use hold for a concrete blocker. Negative findings are useful.

Goal: edit the same SD Pack on either instrument, then return it. Keep Tracks and Rhythm native, with no companion files required. Use one miniMIDI engine and separate storage adapters. Work on copies only. Never replace originals, infer empty bytes from zeros or drop unknown fields. Save as a new tree after validated preview. Native miniMIDI projects retain exact originals, references and reversible changes. Restrictive conversions report losses, approximations and rendering choices before consent. No generic engine regressions. Parsing, allocation and preparation stay outside bounded 32-sample DSP blocks.

Local read-only inputs /tmp/minimidi-circuit/{Tracks.zip,Rhythm.zip,SHA256SUMS}. Use local fixtures by reference, provide acquisition instructions and original synthetic redistributable fixtures. Verify licenses and attribution for code and content independently. Do not commit or distribute vendor Packs, patches, samples or private recordings. Avoid duplicate work. Let downstream owners consume pinned exports via git archive or staged handoffs. First four rounds work independently on paths relative to archive root and immutable bytes. Report SHA256, size, offsets from zero, lengths, raw values, evidence and confidence. R187 owns whole-tree assembly, others supply per-file adapters. Compare unchanged files byte for byte and edited files against explicit allowed spans. Test malformed/truncated and unfamiliar inputs. Treat every proposed field as a hypothesis. Distinguish format preservation, decoded musical function, audible fidelity and device acceptance in every handoff. No device claim from self-roundtrip. Prepare controlled single-change comparisons for Components and real devices later. Report firmware scope and uncertainty.

Prioritize playable slices and reusable C++/WASM where useful. Provide simple interactive visual inspection and opt-in audio where appropriate, local-only user-selected Packs, reproducible muted tests, timing and memory, limitations and the shared checks affected. Keep initial work focused on evidence and software, no firmware releases. Use Studio, Crossing, existing sequencer, patchbay, DSP-VM, mMedia and surface work. Challenge duplication and flag architecture-changing findings early.

## Web demos

Each current and future owner publishes an interactive musical demo on their existing Labs page. Hand off a verified URL, replay steps and portable static assets. Keep relative paths, the top-left Labs return link and shared sound preference. Offer an original playable example, clear visual feedback, Enable sound / Mute sound and Stop. Support optional user-initiated Web MIDI where useful with a simulated alternative. Test in software only.

Let visitors open their own Tracks or Rhythm files locally, including relevant standalone files and Pack folders or ZIPs. Never send user material to a server. Handle unfamiliar inputs, missing assets and size limits explicitly. Preserve originals. Show visible credits linking every external source used, authors, contributions, versions, adaptations and licenses. Retain required notices and check rights for assets separately.

R198 investigates integrating [Web Tracks by Namir Sayed-Ahmad Baraza](https://webtracks.namirsab.dev/) for direct comparison using reviewed, pinned [MIT source](https://github.com/namirsab/circuit-tracks-tools/tree/main/webapp). Prefer local integration without remote services. If blocked, document why and offer a credited comparison link without transmitting files.

R199 publishes the combined hosted Labs showcase, incorporating completed rounds including R187–190 and R194 through the integrated demos. Verify links, independent user files, audio controls and credits, and prepare static gallery entries. Report gaps explicitly. No remote push.

## Browser listening test

R198 owns one hosted Studio playlist for every project from both official demo ZIPs. Let listeners select both local archives together without unpacking, with direct official download links below. Group by Pack and name. Include Play all, individual selection, previous/next, Stop and shared mute. Play each actual arrangement using its own patterns, samples and patches wherever decoded. For looping projects use a clear finite listening pass and allow staying on a favourite. Label approximations, substitutions, missing parts and incomplete arrangement playback per project. Never silently substitute a generic song. Keep archives local and unmodified.

R199 independently verifies the hosted player's browser playback for all 47 projects (Tracks factory 16, DLR 7, Shadow Child 8, Rhythm factory 16). Exclude __MACOSX resource forks. Verify advancing transport and rendered audio per project with output muted, navigation across Packs and end of queue. Report silence, failures and fidelity gaps individually. Link the playlist prominently from the showcase.

## Sources
- [Tracks SD](https://support.novationmusic.com/hc/en-gb/articles/360019663719-Manually-setting-up-Circuit-Tracks-SD-card-packs)
- [Rhythm SD](https://support.novationmusic.com/hc/en-gb/articles/4402771846930-Manually-setting-up-Circuit-Rhythm-SD-card-packs)
- [Tracks tools](https://github.com/namirsab/circuit-tracks-tools)
- [Unofficial NCS](https://github.com/namirsab/circuit-tracks-tools/blob/main/docs/ncs-format.md)
- [Web Tracks](https://webtracks.namirsab.dev/)
- [Tracks guides](https://downloads.novationmusic.com/novation/circuit/circuit-tracks)
- [Rhythm guides](https://downloads.novationmusic.com/novation/circuit/circuit-rhythm)
- [Tracks ZIP](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm ZIP](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986)
