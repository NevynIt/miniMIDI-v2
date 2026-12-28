# Hardware Designer implementation plan

The [expanded catalogue and mobile replay](evidence/H17.md) follow the original milestones below.

**First result.** Open the Configurator from Labs on a phone or desktop. Choose a Pico, add an OLED, inspect its I²C address, change the profile in YAML and see the block update. Save the unfinished design, reopen it in a fresh browser session and recover the same choices. No board, compiler or firmware installation is needed.

**Destination.** Give someone else a hardware design they can assemble, check and pass to the Firmware Designer. They should know which wires to connect, which are already fitted, which constraints remain and how the configurator reached its conclusions. A valid plan is not evidence that the physical device works.

The maintained application lives here. [Round assignments](rounds.json) mirror the [primary ledger](../labs/orchestration/rounds/PLAN.md). These are planned rounds. Registration starts no work. Keep the C++ campaign paused.

## Three demonstrations of the same application

### 1 · Catalogue and editable design · R547–R551

Start with the [primary target](docs/adr/0008-primary-board.md). Use one [editable library](docs/adr/0016-catalogue-revisions.md) of component profiles and a separate hardware project. One example of each is enough to agree on the first interface between teams. Then develop the interface, files and independent fixtures in parallel. The view and YAML must agree after editing in either direction. A typo must leave the text repairable and preserve the last valid diagram.

The standard ZIP supplies Pico, Pico 2, OLED, SPI SD and audio DAC profiles with cited sources. Do not copy a board's default wiring into every project. Show which data comes from a profile and which choices belong to this particular build. Keep the first view small. No solver, USB access or audio engine is required to try it.

### 2 · Connections and suggestions · R552–R554

Build the [Pico replay](evidence/C02.md) with an OLED on GP6/7 and an SPI reader using GP2/3/4. Assign its chip select to GP6 deliberately. Name both uses, retain the locked wire and propose GP5 if available. Declining changes nothing. Accepting updates the diagram and YAML. Add the DAC and save the repaired design separately.

Display buses explicitly. Show the role of each participant, grouped signals and pin detail. Distinguish an electrical conflict from a resource choice deferred to firmware. Use the actual profile constraints to check [native and PIO alternatives](docs/adr/0017-resource-allocation.md). Never promise a PIO solution solely because the target contains PIO. Verify a second TDM clock driver is rejected and a virtual target needs no invented pins.

### 3 · Assembly and handoff · R555–R558

Save a wired group, expose selected ports and find a hidden I²C conflict through an exposed bus. Reuse [Probe Hub's wiring interaction](../labs/probe-hub/wiring/README.md) for a checklist by component, signal and colour. A checkmark records physical assembly. A lock constrains proposals. Neither proves functionality. Reopen a partly assembled project and verify both states survived.

Hand the next designer the selected hardware, connectivity, locked assignments, known reservations, remaining choices and evidence for each check. Show a read-only summary derived from the project, without creating a sixth file type. A simulated replay must never mark real hardware verified.

## Delivery and independent checks

Use the existing named Astra low seats. The coordinator checks the primary ledger, stop file, reserve, branch and claim before dispatch. At launch configure a dedicated allowlist and watcher for these rounds, verify the first receipt and check that a missed wake can be recovered from ledger history without duplicate claims. The preparation dispatcher is restricted to R542–545. Use one active claim per owner, four owners maximum. Merge only reviewed changes and require accepted dependencies before starting a successor.

Each demo uses the same proposed Labs route `/minimidi/configurator/`. Follow [Labs hosting](../labs/environment/README.md) and [return navigation](../labs/AGENTS.md#return-to-the-labs-index). Register a free port and index entry with the first working build. Test nested paths, direct links, keyboard, touch and narrow screens locally. Give the host agent the route and start command for separate sync. Do not claim external availability from a local check.

The reviewer uses independent inputs and expected results, including edits made outside the graphical editor. Save the tested revision, commands, limitations and a short replay in each round's evidence file. The coordinator replays the critical path and routes material defects back to their owner before advancing. Preserve each reproduced defect as a regression check. Keep one coherent working revision available between demos.

## Later work

[Hardware diagnostics](docs/adr/0009-hardware-drafts.md) require a separate bench authorization. Prepare a USB serial and RAM diagnostic design only after the offline workflow is usable. Never drive undeclared pins. Do not require an external probe. Leave physical testing, installation and the Firmware Designer outside these rounds.

Preserve the [five formats](docs/adr/0006-reusable-profiles-and-songs.md) and [YAML and binary decisions](docs/adr/0015-source-and-device-formats.md). Before deployment test editable round trips and direct binary access. Do not build the binary compiler to ship the first editor. Full Rack simulation, USB enumeration policy, SD startup and recovery remain later milestones. Follow [One miniMIDI experience](../docs/one-minimidi.md) for cross-platform behavior.
