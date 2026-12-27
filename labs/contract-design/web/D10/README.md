# D10 · Native packages and stopped installation

Use one package for a module across memory profiles. Choose an exact binary variant offline. Install only the final linked bytes while stopped. Call the existing C entries directly during performance. [Header](contract.hpp) · [Executable checks](acceptance.md) · [Evidence and coverage](DECISIONS.md).

## Three jobs for the developer

1. **Author.** Implement the processor with D03R and emit MINIMIDI_JOB_V1 once or export individually typed C functions for a library. Give each exported name one schema and declare every imported name with its expected schema. Keep mutable state per instance. Declare shared immutable objects once.
2. **Prepare offline.** Select the variant by Target and Binding. Pass the selected Module rows in local initialization order to minimidi::native::check. Resolve and audit with the target linker. Reserve contiguous units for the whole linked residence, separate cells for data and separate stack space. Bind the resulting verified plan to the actual pool. Verify activation groups and call Pool::fits for every residence before retiring anything.
3. **Install stopped.** With exclusive ownership, stage all slots with Slot::stage, construct the required typed objects, then call Slot::activate in verified group order with stable Instance rows. Publish the schedule only after every required slot succeeds. At retirement quiesce first, call stop and destroy objects before reusing storage. Never copy an active slot.

All forms are in namespace minimidi::native. Word is unsigned 32-bit. Rows borrows a C array or a pointer and count. Zero count allows null. All nonempty ranges must be real, adequately sized objects. Keep metadata immutable and outside the destination. The contract handles trusted native modules. No C++ pointer or function pointer is a file offset.

## Package v1 · offline interchange

One package is a directory with manifest.json (UTF-8, no duplicate keys) and a relocatable ELF object per Arm variant. Use the same logical manifest for host builds with separately linked native or WASM artifacts. Below is the required field grammar. Records use the listed member names, lists are ordered arrays, identifiers are nonzero unsigned 32-bit catalogue numbers and byte sizes and offsets are unsigned 32-bit integers. Unknown version, missing field, ambiguous match or unsupported requirement fails preparation. Empty lists are explicit. No generated executable is portable by implication.

| Record | Members and interpretation |
|---|---|
| Root | format = 1, module, revision, variants[] |
| Variant | machine, convention, abi, binding (direct or context), object (local filename), sha256 (64 lowercase hex digits), sections[], exports[], imports[], resources[], entries[], audit |
| Section | name (unique ELF section name), kind (text, rodata, data or bss), bytes, align (power of two). Match allocatable content exactly including permitted literal pools. BSS occupies memory only |
| Export | name and schema IDs, symbol (defined ELF name). Schema pins version, kind, extent, alignment, fixed field offsets, mutability, units and callable signature as applicable |
| Import | name and schema IDs, symbol (undefined ELF name or JSON null for an init-only edge), neededAtInit (boolean). Supply approved constants, engine services and named regions through selected providers. Resolve optional features by selecting a variant with a complete closure |
| Resource | name, schema, bytes, align, scope (shared, instance or scratch), access (read, write or view), memory (sram, flash or external). Include context, heap, stack and maximum scratch as applicable. A view is borrowed for one invocation |
| Entry | name (export ID), role (prepare, connect, stop, pb, rr or call), work and bound IDs into the associated evidence catalogue. No scheduled entry required for a library |
| Audit | ID resolving to exact build flags, toolchain, object digests, schema dictionary, disassembly, call and memory closure, stack and workload bounds and qualification limits |

The shared catalogue binds module revision, provider identity and version to IDs before projection into Module. Reject colliding IDs and schema drift. Use additional exports to express non-callable dependencies. An init-only import uses "symbol": null and "neededAtInit": true with the exact name and schema of a real provider export. It creates an ordering requirement without an undefined ELF name or relocation. Reject missing or empty symbol fields, null on any other import and any attempt to satisfy an actual undefined reference this way. Reject unresolved weak symbols or hidden imports. The package carries relocation records in the object, with section, site, symbol, kind and addend per ELF. No parallel relocation language. Metadata normalization and trusted input verification belong to T01–03. check operates on that projection, not raw files. It checks valid target triples, binding tags, unique exports, exact required schemas and earlier providers for neededAtInit. It neither chooses variants nor validates machine instructions.

### What changes the binary

Machine pins ISA, instruction features, byte order and pointer width. Convention pins calling and floating-point ABI, alignment and toolchain interoperability. ABI pins engine version, function table extent and layout rules. The fourth key, binding, selects direct or context within each module. Record that choice in the plan even when both variants have identical exports. Different modules may use different bindings. Never reuse an M33 build on M0+ by changing the pool. PC, Pi Zero, mobile and browser require independent builds. Fixed point or floating point choices that change required features, ABI, layout or timing need matching evidence.

For the initial little-endian Arm object subset allow only aligned R_ARM_ABS32 words and halfword-aligned R_ARM_THM_CALL Thumb BL sites. Use the ABI addend including the encoded branch bias exactly once. Preserve Thumb state in callable pointers. Check actual instruction, symbol type, section bounds, target, alignment, non-overlap and representable range. Reject unsupported encodings, out-of-range calls, unexpected veneers, constructors, TLS, guards and unaccounted runtime helpers. Retain ABI-required metadata in the audit or reject that build. Use the offline toolchain for layout and resolution. No runtime fixups, GOT lookup or byte-pattern patching.

### Prepared image v1

The builder emits one verified plan and a binary prefix per contiguous residence. The plan records format 1, unique plan ID, selected modules and bindings, machine/convention/abi, base, resident bytes, payload length and digest, aligned section map, resolved exports and entry offsets, resource ranges and permissions, instance and connection order, schema IDs and linked evidence including D06 schedule identity. Bind **all** of these to the trusted installation record. A changed placement, helper, direct address or binary requires a fresh plan. Never take a package's own digest as authority. Compare against an independently approved record and check exact file length before projecting Image. No struct dumps.

Place text, constants, initialized data and deterministic padding in the prefix, then zero storage up to resident. Validate intervals without wrap, overlaps or writes into read-only destinations. Check entry offsets inside executable sections, with correct Thumb tagging. The offline map proves alignment and separation. Stage copies the prefix and zeros the tail only. One linked closure can share a residence. Charge units(resident) contiguous 2048-byte units per reservation including internal padding. Charge cells(bytes) of 64 bytes for separate arena resources after alignment. Example sizing of 1808 resident bytes including 400 BSS consumes one unit and copies 1408 bytes. Three separately aligned 136-byte states require nine cells. Pool base is a 64-byte aligned target address, bytes covers the exclusive reservation and ram maps it. Partial units never count. Check physical mapping, alignment, code visibility barriers and cache maintenance in the platform adapter. Host probes model 32-bit target addresses. A host function pointer never passes through Word.

Pool::fits compares the trusted target, plan and base, validates the prefix and range and checks capacity. A failed stage leaves RAM untouched. Slot models a single writable residence. Installed XIP code needs separate read-only deployment and evidence, with mutable contexts in RAM. Never stage into flash. Validate the entire plan and reserve all pools before writing any. The owner pins loaded code and shared providers until the last consumer retires. No active compaction.

### Prove the activation order before retiring the old plan

One activation group is the complete ordered list of instances for one Slot and its residence. A library may have an empty group. Record each instance exactly once, with its setup, backing resources, preparation prerequisites and the peers whose prepared state its connect hook reads. Bind these facts and the ordered groups to the plan ID. Resolve peer identities per instance even when many instances share a module. Changing the grouping requires fresh verification.

The planner checks two rules for every dependency. Number groups and their rows in execution order.

| What a hook needs | Required position of the provider |
|---|---|
| Prepared state during prepare | Earlier group or earlier row of this group |
| Prepared state during connect | Earlier group or any row of this group |

Slot::activate prepares **all rows of that slot** and then connects them before returning. Staging another slot only initializes bytes. For example, if A and B each connect to the other's prepared state, neither split order works. Place them together in one residence and activate both rows in one call. If co-placement cannot fit, refuse the plan before retirement. A one-way connection can use a separate earlier provider group. No connection may require another connection to have completed.

If precise connect evidence is absent, group all potential peers together, including peers reached through setup or shared services. Reject an unknown peer set or unproven prepare order. A proven address-only cycle imposes no activation order. Never invent neededAtInit edges for connect-only dependencies. Validate group and row order offline alongside catalogue check and all reservations. Neither check nor Pool::fits reads hook dependencies. No runtime graph search is required.

## Calling and replacement

Use processing::Prepare, Stop, Process and Service from D03R. Prepare receives state and a const setup pointer, connect uses Service on state, stop returns void. Success for init and connect is zero. Keep setup valid through stop and use null only where the provider allows it. Process receives state, absolute 64-bit block index and a const port view for the agreed 32 frames. Service receives state alone. Use D03R Result codes and its failure and discard rules. Only matching schemas cross the boundary. Never pass an STL object, allocator ownership or exception. Construct a live aligned Job before prepare. No implicit lifetime for objects in copied bytes.

Resolve the selected stable D08 route once at the owner cut. Pass the current typed Ports to Process. Do not retain it after return. Immutable table addresses can stay direct in either case. Changing a view never patches code. A direct reference to the destination itself requires a stopped relink. Bind the concrete call with D04R inclusive evidence and the prepared D06 entry. Count all linked helpers, views, stack, timing reads and interference. MCU PB requires the entire reachable closure in internal SRAM. Keep unqualified work offline. No package lookup or Slot check belongs inside processing.

Local prepare may use only already prepared prerequisites. A pure link cycle is fine. Connect only after the group and all required earlier peers are prepared. Connections must be independent of peer connection order. Disallow unbounded recursion and require explicit delayed state for musical feedback. A malformed instance list leaves the slot staged for retry. A failed prepare cleans its own partial state. The slot stops prior successes in reverse order. A connect failure stops every prepared row in reverse order. Hooks must tolerate partial connection and never depend on an already stopped peer. Both failures empty the slot. No start is implicit. An empty list activates a library.

Pin every backing residence, hook target, row, setup, shared provider and live state through the entire transaction and reverse cleanup. Publish nothing while groups are activating. On failure abandon the transaction. The failing slot unwinds its own successful preparations as described above. Stop earlier successful groups in reverse activation order, then call stop on remaining staged slots, including any with malformed rows. Only after all stops may the owner destroy objects and release pins or reuse bytes. Normal retirement uses the same reverse group order. An active slot indicates local success only.

One serialized owner keeps exclusive access and passes only the verified instance set for that plan. No concurrent mutation or callback reentry. Remove scheduled references, drain devices, replies and cross-core users and settle note obligations before stop. Stop discards even a staged image logically. Failure after overwriting the old residence leaves playback stopped. Reload a known good plan explicitly. Publish a fresh epoch at the agreed frame only after every dependency succeeds. Keep recovery and the loader's own storage path independently resident.

## Hear the route change

Open [the player](player.html) and press Play. All three mixes start on the same low note. On beat three, Pass the melody reaches the high voice, Bass alone stays low and Build a chord routes all three voices together. Mute keeps the clock running. Stop resets the phrase. Changing the mix starts a fresh render.

[listen.cpp](listen.cpp) uses D10 to stage three pitch increments and activate three independent D03R jobs. One linked voice routine calls the same [pulse helper](helper.cpp) for each. Even unheard voices keep their phase. During the 3000 blocks only the destination views change at beat boundaries. The mix adds an attack and fade, then Web Audio loops 96,000 mono samples at 48 kHz. The display follows the audio clock. The browser executes the linked WASM implementation. The staged bank contains setup data only.

For the stopped swap and failure cases, run [examples.cpp](examples.cpp) with [support.hpp](support.hpp) and helper.cpp using [the build instructions](CHECKS.md).
