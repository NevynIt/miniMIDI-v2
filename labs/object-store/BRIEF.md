# Persistent object store

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Preserve original SF2 banks, Decent Sampler presets and samples. Support read-only random access, validation of separate [browser indexes](../orchestration/rounds/SAMPLER.md) and invalidation on media change. Benchmark reads before any scratch writes.

**Goal:** complete Jill's configuration-object storage idea, including the unfinished lifecycle and compaction work, as a reusable C++ store with simulated and physical storage backends. Follow [shared guidance](../AGENTS.md).

## Original work

Read [mod_config.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_config.cpp), [mod_config.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_config.h) and [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md). Recover variable-sized records, replacement/invalidation and reference handling. Defragmentation is unfinished; the old native-pointer assumptions need attention when moving between PC, WASM and Pico.

## Full experiment

Deliver named/typed objects, creation, retrieval, update, deletion, reference handling, capacity reporting, compaction and reopen/recovery. Reuse the existing approach where sound and complete missing mechanisms. Choose a portable representation for persistent references rather than storing desktop addresses.

The flash model should include erase/program constraints and interrupted writes so recovery is a meaningful part of the exercise. Build a web explorer showing records, live/obsolete data, free space, references and operation history. Let Jill modify objects, compact, interrupt operations, reopen the store and inspect/export images.

Test everyday storage workloads, full/fragmented states, reference changes and interruptions during updates/compaction. Concentrate deeper checks on data-loss risks without postponing the rest of the store indefinitely. Explain the format, recovery guarantees and limits, code reused or changed, and how a Pico flash adapter would connect. The intended result is the complete object lifecycle, not only a successful write/read demonstration.

## Flash, SD and the virtual filesystem · port 8105

Extend the store to real Pico flash and removable SD alongside the fault-injectable backends. Define the VFS namespace, mount and media identity, handle lifetime, concurrency, durability and error reporting. Budget erase cycles, flash execution stalls, buffering and SD latency. Agree protected firmware and recovery regions with [Stack Boot](../stack-boot/BRIEF.md). Keep ordinary file operations out of those regions.

Publish an immutable, **read-only USB mass-storage snapshot** of explicitly selected files. Own the consistent view, capacity, generation, refresh and release rules. Coordinate block access, host write rejection, eject and re-enumeration with [USB Descriptors](../usb-descriptors/BRIEF.md). Local changes must never alter blocks under a mounted host or expose a writable live filesystem.

Show files, objects, mounts, space and snapshot generation in the explorer. Test power loss, a full volume, SD removal or replacement, stale handles, local edits during host reads, attempted writes and remount. Verify the exported bytes and recovery independently. Use disposable media on an assigned bench and simulated SD for stock-board demos.
