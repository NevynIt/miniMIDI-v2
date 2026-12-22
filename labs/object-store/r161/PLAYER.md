# R161 player interface

Copy `runtime/` and `fixtures/Night.mmp`. Link nothing extra for playback. Run `bash smoke.sh` here for the native example, or `bash smoke.sh all` for the WASM comparison and Cortex-M0+/M33 objects. The example uses asserts with side effects, so leave assertions enabled in tests. Production functions work with NDEBUG.

Use static storage for the following objects. All callbacks and commands are serialized by the caller. Controls and frames use the R164 clock. Dispatch notes to the selected part at the current absolute frame and split blocks at events. No source or MIDI channel identity enters the sampler.

```cpp
#include "mm161.hpp"
static mm161::Project project;
static mm161::Stream voice;
static mm161::Project::Scratch setup;
using mm161::Status;
// image is the unmodified MMP1 byte array, valid until retired.
Status install(const uint8_t* image, uint32_t length) {
  auto s = project.open(mm161::Source::bytes(image,length),setup);
  return s==Status::ok ? voice.load(project,"Dusk.wav",60) : s;
}
```

- See [example.cpp](example.cpp). Check every status with `mm161::reason(status)`. Call `voice.note(60,103)`, then `service()` in the storage phase before each block of 1–48 frames. Call `render(int16_t* out, unsigned frames)` in the audio phase. It overwrites a stereo interleaved buffer at 48 kHz. Sum with headroom. It never calls storage. `off(60)` releases in 64 frames, `panic()` clears immediately, `detach()` also invalidates the patch. Report any service error or underrun, silence that part and explicitly reload.
- One unlooped PCM16 voice per Stream. Wood.wav is a short strike. Dusk.wav is a 3.5 s prepared sustain, both rooted at MIDI 60. First page pinned and two rolling 2 KiB pages. Busy refuses another note or replacement until release. Use the common allocator for multiple voices. Pass optional fourth argument to load for the RAM budget in bytes, third to note for allowed source B/s. These are admission checks. No hidden stealing or substitution.
- `load` requires a live, stable Project. For live project replacement, open and validate a separate candidate, keep both media immutable and at stable addresses until old voices retire. Do not copy objects. Keep the existing binding on refusal. Pin a new session ID on every attachment. A Source callback reads exactly the requested bytes or returns false. Its epoch callback must be cheap, synchronous and return zero on loss. I/O callbacks run outside render.
- Store opaque, versioned byte sections with `mm161::Builder builder(buffer,capacity,generation)`, `builder.add("graph.pb",data,n)`, `builder.copy(project,"Dusk.wav")`, then `uint32_t used=builder.finish()`. Check all booleans and nonzero used. Reopen exactly used bytes. A new project must use separate storage from all inputs. Pass a Sink to stream into an inactive slot. No heap is required. `Project::find(name)` returns a borrowed Entry pointer, `read(name,offset,dst,n)` checks bounds. The caller validates the application schema and owns routing, transport and tape.
- MMP1 has 20 entries, nonempty bodies, names of 1–35 ASCII bytes, case sensitive and relative, using letters, digits, dot, underscore, dash and slash. First 16 bytes are magic MMP1, total bytes, nonzero generation and count. From offset 16 each record holds a 36-byte NUL-terminated name, byte offset, byte length and IEEE CRC32. All integers are little-endian uint32. Directory CRC32 at 1020 covers bytes 0–1019. Payloads concatenate in directory order from 1024. No padding between records. CRC detects damage only. No project names need to be interpreted as host paths.
