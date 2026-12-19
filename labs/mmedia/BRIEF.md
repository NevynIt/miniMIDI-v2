# mMedia

**Provisional browser lab · port 8107 · `/minimidi/mmedia/` · round unassigned**

## First session

Start with Jill’s ZIP of the unfinished experiment. If it has not arrived, ask for it and pause. Read the included notes, identify what already works and what is missing, then revise this brief and discuss the open decisions with Jill before implementation. Keep the original archive and personal media out of Git and the public site.

## Working scope

Help musicians explore and manage the samples, instruments, songs and effects on miniMIDI’s SD card. The same web interface should work in two situations.

- **miniMIDI connected over USB** — browse the files the device exposes through USB mass storage (MSC). The current [Object Store](../object-store/BRIEF.md) design exposes a read-only snapshot. Identify which management actions can work within that limit.
- **Card connected directly to the computer** — open a locally mounted SD card without miniMIDI. Discuss which edits should be supported and how to protect the original files.

Review the [sample indexing plan](../orchestration/rounds/SAMPLER.md) and [USB work](../usb-descriptors/BRIEF.md) against the prototype. Use the ZIP’s site notes to propose how the workbench will extend the [GitHub Pages gallery](../../docs/showcase/README.md). Keep card contents local and distinguish the public demo from the authenticated Labs workbench.

## Round proposal

After review, propose a focused [experiment round](../orchestration/rounds/README.md) with a concrete acceptance check for each connection mode. Discuss its size, dependencies, ID and placement with Jill. Nothing is scheduled or claimed yet.

Follow the [shared lab guidance](../AGENTS.md). Work in `/workspace/labs/mmedia/labs/mmedia` on `labs/mmedia`. The planned page gives way to a workbench listening on `0.0.0.0:8107`.
