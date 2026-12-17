# Running the instrument

## Use the native prompt

```text
cd /flash
ls
run orbit.lua
status
lua
x = 21
?x * 2
mm.dsp.patch("lowpass")
mm.dsp.set("cutoff", 840)
:status
exit
save
```

An empty port owns no Lua state. Each interactive shell has private globals, standard libraries, module tables, history, input, output and errors. The last applied instrument edit wins, even if a later statement raises an error. File changes are also shared. Workspaces have equal authority and may interrupt one another.

| Task | Commands |
|---|---|
| Look around | `help` or `?`, `bindings`, `status` or `shells`. In a shell use `:status`, `:cd /sd` etc. |
| Play | `note 60 95`, `note 60 0`, `panic`. Exit leaves notes alone. Panic also clears the pattern and effect history. Running scripts can play again. |
| Run a test | `eval print(mm.time())` or `run /flash/probe.lua`. Both close automatically. |
| Keep a workspace | `lua`, `?expression`, `history`, `exit`. Incomplete Lua chunks prompt for another line. Shell history holds up to 1 KiB. Each completed chunk has its own locals. |
| Leave a job running | `start /flash/sweep.lua`, `status`, `stop 3`. It modulates Ring every 25 ms until stopped or the patch changes. Slots 0–2 are the consoles. Slots 3–5 are opt-in background jobs. |
| Recover | Ctrl-C closes the foreground workspace and cancels input. `stop ID` can target another port. `timeout 30000` closes this port's idle shell after 30 seconds. `timeout 0` disables expiry. |
| Change UART role | `uart 1 binary` or `uart 1 console` from another port forcibly resets UART 1. A Lua request to change a busy port's role is refused. |
| Spend the free memory | `delay 48000` takes 96,000 bytes for a one-second native delay. Set `mm.synth.set("delay_feedback",0.5)` to hear it. `delay 0` frees it. |
| Work with files | `pwd`, `cd path`, `ls [path]`, `show path`, `upload path`, `uploadhex path`, `delete path`. Use absolute names or paths relative to this console. |
| Recall a scene | `save [path]`, `load [path]` and `boot [script]`. Save and load default to the provider's settings path. Boot restarts the entire instrument. |

### Terminal transfer and boot

Paste this into the native prompt, waiting for each reply. A file upload accepts multiple lines. Finish with `.end`, cancel with `.abort` and escape an initial literal dot by doubling it. For binary transfers use `uploadhex` with complete byte pairs on each line. Send short lines on a small device. `--batch` waits for foreground jobs between lines and works with redirected input.

```text
upload /sd/boot.lua
mm.midi.route(1, 0)
mm.lua.doString(mm.fs.read("/flash/orbit.lua"))
mm.synth.set("gain", 0.25)
.end
boot
status
save
delete /sd/boot.lua
boot
```

The second boot uses only the saved image. Boot closes jobs, clears playback and the delay, installs defaults, tries the saved image, then runs optional source against a candidate configuration. Missing source costs no Lua heap. On failure it discards pending configuration. Sounding a note, sending MIDI, changing UART mode, transmitting bytes, issuing panic or writing files has immediate effects. A boot script cannot resize the delay. A build compiled without Lua skips source entirely.

In the native executable arguments take effect left to right. `--script examples/glass.lua` reads an explicit host file once. `--file /sd/boot.lua examples/orbit.lua --cmd boot` seeds the provider before invoking startup. `--image input.mml` and `--export output.mml` move configuration bytes. `--wav output.wav 10` renders 10 seconds at 48 kHz mono PCM16. `--interactive` enters the console after earlier operations.

### Try a binary peer

Leave UART 1 idle, then run `run /flash/wire.lua` on USB. The bytes `a5 01 ba 04 6c 65 61 64` appear on UART 1. In the web console select UART 1, send `ff 00`, switch back and run the script again. It reports the reply. Restore with `uart 1 console` from USB. On Linux, [the PTY test](../tests/ports.py) also stalls one reader, talks through the others and exchanges bytes including NUL.

## Bindings

The [registry in runtime.cpp](../src/runtime.cpp) is the source of `bindings`, `mm.modules()` and the browser's searchable list. Jill's implementation used `mm` even though its help mentioned `mM`. `print` and `mm.stdio.print` write to the originating console. Errors use the same path. Output to a disconnected or repurposed console is suppressed.

| Lua calls under `mm.` | Meaning |
|---|---|
| `time()`, `sleep(ms)`, `stats()`, `modules()`, `panic()` | Host milliseconds, cooperative sleep (1–86,400,000 ms), resource snapshot, API text, immediate silence. |
| `synth.note(k,v)`, `synth.pattern(notes[,bpm])` | MIDI key and velocity 0–127. Zero velocity releases. Up to 32 sixteenth notes, −1 rests, 1–12,000 BPM. An empty table stops sequencing. |
| `synth.wave(bytes)`, `synth.delay(n)` | Install exactly 1,024 signed little-endian 16-bit samples. Resize a separate mono delay to `n` samples. |
| `synth.get(key)`, `synth.set(key,value)` | Set gain, delay_feedback or a parameter of the current patch. Extreme gain and feedback are deliberate. |
| `buffer.read(name,i)`, `buffer.write(name,i,value)` | Zero-based `wave1` (−32768…32767), `velocity` (128 values, 0–127) or `tuning` (128 frequencies, 0–192000 Hz). |
| `midi.send(cable,status,data1[,data2])`, `midi.route(cable,transpose)` | Inject raw byte values into the instrument. Cables are 1–16, route 0 accepts all. Transposition is −127…127. Native processing understands notes and CC. |
| `dsp.patches()`, `dsp.patch([name])`, `dsp.parameters()`, `dsp.get(key)`, `dsp.set(key,value)` | Discover patches, read or select one, inspect current controls and change them. Selecting a patch reinstates its defaults. |
| `uart.mode(port[,role])`, `uart.read(port[,n])`, `uart.write(port,bytes)` | UART 0 or 1. Roles are `console` or `binary`. Binary reads consume available bytes. Writes return the accepted byte count. |
| `config.set(name[,id],bytes)`, `config.get(name[,id])` | Native records. Up to 16, with 8,192 bytes of combined payload. Optional ID 0–255 appends a NUL and a byte to the key. Combined key length 1–63 bytes. |
| `config.export()`, `config.install(bytes)` | Exchange a validated full image. Invalid bytes leave settings alone. |
| `fs.list([folder])`, `fs.read(path)`, `fs.write(path,bytes)`, `fs.remove(path)` | Provider names, bytes or nil, replace, remove. Writes can be refused. |
| `lua.doString(code)`, `lua.compile(format)`, `lua.hex(bytes)`, `lua.unhex(text)` | Evaluate text in the current workspace, compile a binary schema or convert hex. |

### DSP VM

The PC and browser assemble and run the [sibling lab's patch programs](../vendor/dsp/examples/) using its floating-point VM. The native eight-voice wavetable synth feeds one 64-frame block at a time. Patch assembly and control updates happen outside sample processing. MIDI CC mappings survive Lua teardown. CC 120 and 123 invoke panic.

| Name | First parameter · CC 74 | Second parameter |
|---|---|---|
| `dry` | Bypass | — |
| `lowpass` | `cutoff` 200–9,600 Hz, log | `resonance` 0–1, CC 71 |
| `drive` | `amount` 0–1 | — |
| `ring` | `carrier` 20–640 Hz, log | — |
| `echo` | `feedback` 0–1 | `blend` 0–1, CC 1 |

## Pack bytes

```lua
local fmt = mm.lua.compile("le:'n'B 'flags'<1:3:4> 'notes'{'key'B 'vel'B}['n']")
local row = {n=2, flags={1,3,7}, notes={{key=60,vel=92},{key=67,vel=88}}}
local bytes, after = fmt:pack(row)
assert(mm.lua.hex(bytes) == "02773c5c4358" and after == 7)
local decoded, nextByte = fmt:unpack("@" .. bytes, 2)
assert(decoded.notes[2].key == 67 and decoded.__size == 6 and nextByte == 8)
local edited = mm.lua.compile("B"):pack({64}, bytes, 3)
assert(fmt:unpack(edited).notes[1].key == 64)
```

`fmt:size(table)` checks values and measures encoded bytes. `fmt:pack(table[,base[,offset]])` returns a byte string and next position. A base string is copied and overwritten within its bounds. `fmt:unpack(bytes[,offset])` returns a table and next position. Byte offsets start at 1. Each decoded structure has a byte count in `__size`. Use `tostring(fmt)` or `fmt:print()` to recover the schema.

| Syntax | Wire meaning |
|---|---|
| `le:`, `be:` | Little-endian by default or big-endian throughout. No implicit alignment. Whitespace and commas separate fields. |
| `b B`, `h H`, `i I`, `q Q` | Signed then unsigned pairs of 8, 16, 32, 64 bits. `l L n N` are fixed 32-bit aliases. `X` is an unsigned byte. |
| `f d` | IEEE binary32 and binary64 on these builds. Narrowing to `f` rounds. NaN payload preservation across Lua conversions is unspecified. |
| `? x` | One-byte boolean, then an example of a zero padding byte. Pad bytes consume no Lua value and are skipped on read. |
| `c s p` | One-byte string, NUL-terminated string without embedded NUL, or binary string prefixed with its length as one byte. |
| `'name'H`, `3B`, `B[3]` | Named field, three separate positional values, or a single table of three values. An array stays a table at length zero or one. |
| `'n'B 'items'{hH}['n']` | Earlier named integer gives array length within the same group. Braces nest structures. Named fields also occupy numeric positions on decode. |
| `<1:3:4>` | An array of unsigned parts, first part in the least significant bits. Up to 64 bits in total, rounded up to whole bytes, stored using the selected byte order. |

These builds use Lua's 64-bit signed integers and double precision. Use decimal strings for unsigned 64-bit values above `math.maxinteger`. They decode as strings to keep every bit. For opaque references store an explicit ID and resolve it in a module. Jill's pointer code `P`, borrowed addresses and machine-sized memory casts are unsupported.

Maximum schema length is 1,024 bytes with 96 fields, eight nested levels and counts up to 8,192. Expanded work is bounded separately. Input and output buffers are capped at 32,768 bytes and actual workspace limits may be lower. Invalid lengths, fields, integer ranges, offsets or truncated data raise Lua errors.

## Provider and image boundary

Pass a [Sources](../include/storage.hpp) implementation to `Station`. It supplies `startup()`, `settings()`, `list`, `read`, `put` and `remove`. The provider owns any physical allocation. Reads borrow bytes until the next mutation. Paths are absolute, canonical, limited to 240 bytes and cannot traverse above root. The test provider in [tests.cpp](../tests/tests.cpp) starts from `/factory/main` and uses `/state/voice`, with no SD or flash names. The demo provider uses a 1 MiB logical write budget on hosts and 8 KiB on the probe. It charges path length, 48 bytes per entry and the payload. This is separate from Lua memory.

`MML1` is the lab's versioned format. Fields follow in order, little-endian, with no C++ layout or pointers. The minimum size is 2,753 bytes.

| Bytes | Content |
|---|---|
| 4 | ASCII `MML1` |
| 2,048 + 512 | 1,024 int16 wave samples and 128 float32 frequencies |
| 20 | Five float32 controls for gain, native delay feedback, BPM, patch A and B |
| 128 + 32 | Velocity and pattern bytes. 255 denotes rest. |
| 5 | Step count, MIDI cable, patch index in the table above, transpose + 127 and record count |
| Variable | Sorted records, each with a uint8 key length, uint16 payload length, key and payload |
| 4 | Reflected CRC-32 of preceding bytes, polynomial `0xedb88320`, initial and final XOR `0xffffffff` |

The image contains settings. Source, shell variables, audio history, allocated delay length and active notes stay outside it. Trace records timed commands, parameter and MIDI edits and binary input against a settings image. It uses current files and browser scheduling. It cannot reproduce a live performance sample for sample.

## Execution limits

This is a tool for trusted local operators. Only base, math, string, table, UTF-8 and the registered bindings are exposed. Host file loaders, OS, package loading, debug, raw metatable access and arbitrary memory access are absent. Source loads as text. No security isolation is claimed.

The scheduler rotates through runnable workspaces, one yield at a time. Its default slice is 512 VM instructions on hosts and 128 on the Pico probe. The 2,000,000-instruction limit applies per chunk. An explicit background sleep resets that job's budget. Parsing, memory management, library calls and native functions can still take a long turn. Interrupts take effect when control returns to the host. A quiet shell continues to occupy memory. There is no automatic conflict detection or change subscription.

Host limits are 128 KiB per Lua state, 32 KiB of source and 16 KiB per output queue. The probe uses 42 KiB, 8 KiB and 1 KiB respectively. Output beyond a queue's cap is dropped and counted. Port traffic and provider data can outlive a workspace. The allocator and fixed-cost comparison are described in [the results](results.md).
