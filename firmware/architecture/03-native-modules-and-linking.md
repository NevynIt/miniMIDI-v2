# 03 · Native modules, ELF, relocation and the ABI

[Overview](README.md) · [Previous: memory](02-memory-buffers-and-clock.md) · [Next: asynchronous services](04-storage-and-streaming.md) · [Linking explorer](explorer.html#linker)

## What a native module is

A native module is separately built executable code with declared resources and interfaces. It may be a standard engine component or a custom extension. It may produce audio, transform MIDI, coordinate a sequencer, request storage, or expose a service without having audio ports at all.

A reusable module package contains target information, payload sections, dependency requirements, imports/exports, lifecycle entries and relocation/binding information. Its target key includes the ISA, calling convention, runtime ABI version and binding model. It does **not** contain a requirement to use one particular 16/32/128 KiB module pool.

The offline planner selects compatible packages, assigns their resources and produces target-specific placements. That final linked image is profile-specific. This distinction is the main portability rule:

```mermaid
flowchart LR
  P[One reusable M33 module package] --> L[Offline planner and linker]
  A[Profile A: small native pool] --> L
  B[Profile B: large native pool] --> L
  L --> IA[Linked performance image A]
  L --> IB[Linked performance image B]
```

A module that needs 10 KiB cannot fit in a 2 KiB pool. That is a resource failure, not a reason to create a different source or package for every memory profile.

## Two binding models

| Property | Direct-linked | Context-linked |
|---|---|---|
| Main purpose | Specialize hot execution for known placement and resources | Reuse immutable code across different performance bindings |
| Typical code placement | Internal SRAM for Per Block; other qualified memory for slower entries | SRAM for Per Block; flash XIP or other memory for qualified non-Per-Block entries |
| Resource addresses | Incorporated into linked code/literal words where useful | Stored in a RAM context or associated binding table |
| Code changes when bindings change | Relink/reload only truly immutable direct addresses; mutable port table can be read once per block | Code unchanged; publish allowed mutable data-port views at block boundaries; stopped transition for placement/provider changes |
| Internal state | Allocated and initialized according to the package | Explicit writable state separate from immutable code |
| Reuse across instances | Specialized copies or an explicitly designed shared-state interface | Shared code plus a context for each instance |

These are **binary profiles**, not two necessarily different source codebases. An SDK can expose the same named resources through external symbols for a direct build and context fields for a context build. Producing both is a toolchain feature to validate, not an automatic property of arbitrary C++ source.

Context-linked code is still native code. An indirect pointer does not turn it into a VM. Frequently used pointers can be loaded once per processing block and retained in registers; their per-sample cost can then match a direct build. XIP memory stalls and function-call indirection are separate effects.

For Patchbay-editable data ports, use a RAM binding view resolved once per 32-frame block. A direct-linked SRAM image can still read a mutable binding table at block entry; it does not need a distinct XIP binary model to do this. Immutable table/region addresses can remain directly linked. Per Block admission requires all transitive code, literals, helpers, stack, state and accessed data to be in internal SRAM on MCU targets; qualify exceptions separately. [Timing and routing rules](08-module-execution-and-timing.md).

### Context-linked does not automatically mean position-independent

For flash-resident code, external mutable bindings must live in RAM. Internal code references can either be truly position-independent or be resolved when the flash image is installed at its final location. `-fPIC` alone does not guarantee that the produced binary has no unsupported relocations or writes into read-only sections. Audit the emitted object.

If a package claims relocation-free XIP, all remaining runtime writes must target its RAM state/context, not `.text` or flash `.rodata`. A context-linked package installed for one flash offset may still require a new deployment link when moved elsewhere. Ordinary performance selection should not need to rewrite flash just to change audio buffers.

## Allocation units and resident memory

The selected module allocation unit is **2 KiB**, not a maximum module size. A module can occupy several consecutive units. For a contiguous resident image:

`units = ceil(aligned_resident_bytes / 2048)`

`aligned_resident_bytes` includes its placed code, constants, initialized data, BSS and inter-section padding. It does not magically include the caller's stack, a Lua heap, large shared delay buffers, or separate per-instance state unless these were explicitly put in that same allocation. List every separate reservation.

For XIP modules, describe flash execution/read-only ranges and RAM data/context ranges independently. A compiler may share tables or kernels between instruments. Charge one shared allocation plus each instance's state rather than treating every timbre as an independent full executable.

There is no compaction or relocation of active code in the baseline performance model. A stopped load can assign a new contiguous layout freely. Earlier [R35/R36 pool experiments](sources.md#r-native-pool) inform this work, but their live-move machinery is not a requirement for the new resident kernel.

## ELF: the build-time container

ELF is useful because standard toolchains already describe executable bytes, data, symbols and unresolved addresses. It is not itself a requirement for the MCU's on-device file parser. We can retain complete ELF files for diagnostics on the computer and emit a simpler loading package for the target.

| Part | Meaning | What the loader needs |
|---|---|---|
| ELF header | Format class, machine, file type and table locations | Target compatibility, or equivalent fields in the packed format |
| Section header table | Describes each section's type, file offset, size, flags and alignment | The selected resident sections and their alignment |
| `.text` and related sections | Machine instructions; sometimes literal/address pools | Copy or execute at the planned location |
| `.rodata` | Constants and immutable tables | Copy or leave in a planned read-only location |
| `.data` | Initial bytes for writable variables | Copy the initial image into writable memory |
| `.bss` / `SHT_NOBITS` | Writable zero-initialized storage | Reserve and zero; no corresponding payload of zeros is needed |
| `.symtab` and string tables | Defined and undefined names, types and locations | Resolve offline; export only needed IDs/offsets |
| Relocation sections | Typed records for unresolved address expressions | Apply offline or convert supported residual fixups |
| Debug information | Source lines, types and debugger support | Keep on the computer, not in every device package |

An executable ELF may also have **program headers/segments**, the loading view used by a system loader. Segments and sections are not synonyms. A section-oriented package builder normally starts from relocatable objects or a controlled linked ELF and makes its own explicit loading records. [ELF headers, sections, symbols and relocations](sources.md#t-elf).

`ET_REL` is a relocatable object, commonly a `.o`; an archive `.a` contains object files rather than being a loaded module by itself. `ld -r` combines objects while keeping a relocatable result. `ET_EXEC` describes an executable linked for an execution layout. `ET_DYN` is used for shared objects and position-independent executables. `--emit-relocs` can retain relocation information in a linked ELF; it does not turn arbitrary firmware into position-independent code. [GNU linker options](sources.md#t-ld).

### A concrete size example

Suppose a package needs 1,024 B of code, 256 B of constants, 128 B of initialized state and 400 B of zero state. Before padding it occupies 1,808 B in RAM, but only 1,408 B are copied from payload. With compatible alignment it fits in one 2 KiB unit. Header, relocation records and catalog metadata may stay outside that resident unit. If another 1 KiB of stack is needed, that belongs in the processor's stack budget as well.

For a context-linked XIP build, the first 1,280 B may remain in flash while its 528 B of mutable state and context are allocated in RAM. This changes placement, not the meaning of the variables.

## What relocation actually changes

A relocation record says, in effect: **at this location, encode this expression involving this symbol, using this architecture-specific representation**. It is not necessarily a table lookup at runtime.

Three relevant ARM cases are:

| Record family | Typical patched material |
|---|---|
| `R_ARM_ABS32` | A 32-bit address word, often a literal or data pointer |
| `R_ARM_THM_CALL` | Immediate fields of a Thumb call's PC-relative displacement |
| Thumb `MOVW`/`MOVT` relocation variants | Instruction fields that construct parts of an address |

ARM relocation rules include addends, alignment, symbol type and Thumb state. Branches have finite range and can require a veneer. A Cortex-M0+ backend cannot use arbitrary M33/Thumb-2 instructions. Use the actual [Arm ELF ABI](sources.md#t-arm-elf), not a generic “add the base to every word” algorithm.

```mermaid
flowchart LR
  O[Object code + relocation records] --> S[Resolve symbols to final section/resource addresses]
  S --> P[Patch address words or instruction fields]
  P --> V[Check encoding, alignment, range and target features]
  V --> I[Executable image: ordinary native loads and calls]
```

Most relocations should be applied **on the computer** in the final performance link. A constrained residual loader is useful only where intentionally left in the format. The device does not need a full ELF linker, symbol-name search, GOT resolver or dependency solver for a fully prelinked plan.

### Direct binding to arena resources

A direct build can declare a named external array:

```cpp
extern "C" {
    extern const int16_t mm_wave[];
    extern int16_t mm_output[];
}
```

The linker resolves `mm_wave` and `mm_output` from the configuration instead of another ordinary C object. With arena base `0x20010000`, block 25 starts at `0x20010640`; the final image can contain that address. The inner loop does not need to ask the engine where the arena starts, how large it is, or which buffer was assigned.

On an M0+ this address may be loaded from a literal pool; on an M33 it may be assembled by instructions or loaded as a literal. After the base pointer is in a register, the sample access is a normal memory load. That still has the physical latency of SRAM, PSRAM or flash. “No resource-lookup indirection” is not a promise of zero address arithmetic or one cycle on every target.

A ring has a fixed base and size but a changing position. Resolve base and mask during preparation; compute the block's view from a stable clock reference once per block where practical. Do not bind a rotating “current slot” as if its address were constant forever.

### Values such as masks and lengths

An ordinary address relocation resolves an address, not every constant expression the compiler might optimize. A resource length can be represented as a bound data word, a declared linker symbol handled under a defined convention, or an explicitly described specialization field. Arbitrary machine-code immediates must not be patched by heuristic byte searching.

For an immediate specialization feature, the packer must preserve the field's location, width, permitted range and instruction encoding, and verify the replacement. This is optional toolchain work. A length loaded once per block is a perfectly valid initial implementation.

## Engine API and module-to-module calls

The public binary interface should use C-callable functions, fixed-width fields and explicitly specified layouts. Internal implementations may use C++ classes/templates. Do not pass an STL object, compiler-specific exception, virtual C++ object layout or allocator ownership across the module boundary by accident.

A stable engine function table provides callable services such as parameter access, sequencer control, route selection and asynchronous service submission. On MCU targets, a small ABI root or table can occupy a linker-reserved address. The contract is versioned per target ABI; “fixed” does not mean every CPU architecture has identical pointer widths or the same absolute table address.

```cpp
// Illustrative interface, not a frozen ABI header.
struct EngineAPI;
struct ModuleContext {
    void* state;
    const EngineAPI* api;
    const int16_t* wavetable;
    int16_t* input;
    int16_t* output;
};
extern "C" int32_t module_init(ModuleContext*);
extern "C" int32_t module_connect(ModuleContext*);
extern "C" void module_process(ModuleContext*, uint32_t frames);
extern "C" void module_shutdown(ModuleContext*);
```

Not every module needs every entry. A service-only library can export bounded callable functions without a scheduled callback. Processing and Interaction packages may provide Per Block and/or RR entries; Engine components may expose startup, service or callable entries. Every performance-time entry has an inclusive timing contract; requests can complete later. The illustrative process signature above must receive exactly 32 frames in the baseline. The exact context layout, status codes, registry ownership and lifecycle signature are specification work still outstanding.

A function-table entry can point to an engine module rather than resident kernel code. The loader populates the table before activation and retains providers for the consumers' lifetimes. Compatibility should include ABI version and required table extent/capabilities. Required entries must exist before running; optional services use explicitly agreed behavior. Appending entries is compatible only while the previous signatures and layout remain unchanged.

For very hot local calls, the final performance linker may bind a direct branch instead of a table call. Changing that provider's address then requires relinking the image. Low-frequency control calls can retain context/table indirection. A single call that enqueues a storage request is not permission to block inside the audio job.

## Dependencies and cycles

Packages declare required providers and versions/capabilities. The computer computes the dependency closure, reports missing/conflicting requirements and assigns all placements before completing relocations. All addresses can therefore be known even when A calls B, B calls C, and C calls A.

```mermaid
flowchart LR
  A[Module A] --> B[Module B]
  B --> C[Module C]
  C --> A
  B --> A
```

There are three different graphs:

1. **Link graph:** cycles are acceptable once all symbol addresses are assigned.
2. **Initialization graph:** state must be initialized before a dependent entry uses it. Use local initialization, then connection, then start; an unsatisfied initialization cycle is a configuration problem.
3. **Runtime graph:** recursion can exhaust the stack, and a feedback signal loop needs intentional state/delay and schedule semantics. Successful linking proves neither termination nor musical correctness.

The stopped activation sequence is: place every section → initialize writable storage → apply final bindings → initialize local module state → connect services → publish the prepared schedule → start at the agreed frame. A package dependency must also be available to the loader itself when needed: the SD loader cannot first load its only SD driver from that same inaccessible SD card.

## C++ build policy

Use explicit initialization. No C++ exception unwinding or RTTI is required by the base module ABI. Avoid dynamic global constructors, thread-local runtime machinery and hidden process-wide initialization. Plain zero-initialized or constant-initialized storage is permitted. Explicit constructors called inside `module_init` are possible when their resources are accounted for.

Candidate compiler options include `-ffreestanding`, `-fno-exceptions`, `-fno-rtti`, `-ffunction-sections`, `-fdata-sections` and target-specific unwind settings. `-fno-threadsafe-statics` only removes synchronization for local-static initialization: **it does not prohibit dynamic initialization**. Audit `.init_array`, `.fini_array`, guard functions and unresolved runtime dependencies rather than assuming flags prove a package is self-contained. [GCC options](sources.md#t-gcc).

Compiler-generated helpers such as integer division, soft-float support, `memcpy` or C++ allocation must either be linked into the module or resolved through approved shared providers. Do not remove architecture unwind metadata blindly from every target format without checking the chosen toolchain's ABI requirements.

The initial R17 experiment deliberately forbade writable static sections and constructors. Supporting complete engine modules therefore requires more than reusing its file format unchanged. [R17 implementation](sources.md#r-native-r17) and [R35 packer](sources.md#r-native-pool) are prototypes to extend, not a complete generic C++ loader.

## Package and image contents

The [illustrative manifest](examples/module-manifest.json) records:

- Module ID/version and target ABI/binding model.
- Resident sections and alignments, initialization data and separate state needs.
- Imports, exports, dependencies and lifecycle offsets.
- Named resources, size/format/mutability/placement requirements.
- Relocations or explicitly supported specialization records.
- Functional family, per-entry execution mode, bounded workload and inclusive timing contract, timing-evidence identity and allowed memory/call dependencies. The final plan adds core affinity, order, reserved budgets, service intervals, IRQ/interference assumptions and qualification status.

The [performance plan](examples/performance-plan.json) adds concrete placement, resource addresses, selected implementations, copy/zero/bind operations and schedule. Its JSON is an explanatory representation. The eventual binary encoding should be compact and versioned; IDs, magic values, hashes and exact table widths are not frozen here.

The resident runtime can validate image lengths, target and ABI compatibility, destination ranges and content integrity once during load. These are preparation checks, not per-sample sandboxing. Native code still has firmware-level access and a bad configuration may crash the processor, as accepted in the design.
