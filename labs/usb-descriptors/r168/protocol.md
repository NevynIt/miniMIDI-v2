# Crossing connections in Studio

## Player menu

The local player and the Studio simulator instantiate the same import-free R164 live WASM. The worker mixes the second player into the existing 256-frame stereo packet before the monitor and mute gate. Launching the worker from Crossing suppresses the automatic Afterglow launch. Other Studio pages keep their startup behaviour. The local browser services 768 frames per 16 ms tick. Each frame is interleaved LR signed PCM16 at 48 kHz. Neither browser clock is a real-time guarantee.

The proposed Studio extension uses the existing serialized request queue. Send one printable ASCII line `@x1 ["hello"]` followed by LF. The reply starts with RS (0x1e), then one JSON object and LF. Legacy ERR leaves the local project selected. A successful hello returns `{"v":1,"ready":false}` until a project is loaded. Poll `["state"]` for current applied values. A worker receives the same JSON commands inside Studio's normal worker envelopes. No USB firmware in this package advertises X1.

| Array starting with | Operation |
|---|---|
| begin, write, open | Reserve a length, send contiguous byte offsets and base64 blocks up to 510 raw bytes, then validate the candidate in the inactive WASM bank. A successful open returns a snapshot. Replace old tickets and cancel old gestures. |
| midi, attach, detach | MIDI takes role, ticket, status and two data bytes. Attach takes a role, detach also takes its ticket. Reattach both roles of a disconnected APC. |
| page, sound, command, edit | See endpoint.js, adapter.cpp and R164 reference/bridge.cpp. Input roles 101–106 are keyboard, A keys, A panel, piano, B keys and B panel. Slot numbers start at 1. Surface, channel and step indices start at 0. |
| save, read | Save creates a generation in a download buffer. Read takes a name and a byte offset. Each reply contains at most 4,096 bytes encoded as base64. Only the explicit browser startup button changes the boot snapshot. |
| replay | Execute the unmodified reference on the selected endpoint in isolated WASM using the embedded generation 2 input. Returns lengths for events, pcm and after. Read these three buffers and compare to native hashes. |

The full reference replay includes the common action scheduler and its assertions. Its fixed-point comparison ends before speaker resampling. The interactive live UI drives a separate instance of the same runtime. The serial harness executes the reference at the remote endpoint and fragments every reply across reader chunks. It injects log lines and status polling between requests. It does not time the link or schedule human gestures at exact frames.

## Board remote

The plain-text console uses an independent Web Serial picker and a positive `id` match before control. See the R165 PiZero console and R166 main.cpp, console.hpp and export.hpp. Both use newline commands and CRLF replies. PiZero uses `program` and repeated `get slot offset` hex reads. R166 uses `patch` and the MM166 binary export with little-endian offset and length pairs, directory last and explicit terminal length. Both paths check the downloaded project in a fresh player before offering a file. Downloading never replaces the live session. Inspect errors and reconnect if interrupted.

The board fixture in boards-test.js provides simulated protocol replies and real MMP1 bytes. It does not execute the board firmware. Only the explicit remote controls target these consoles. Neither the common replay nor an upload is automatically sent to a physical board. No media preparation, flashing, boot slot selection or firmware update commands are exposed here.
