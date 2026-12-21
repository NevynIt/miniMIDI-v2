"""Connect pinned station, transport and USB worker in a private build tree."""

import csv, hashlib, json, math
from pathlib import Path

b = Path("build/r84")
p = b / "lua/pico"
trace = b / "trace/build/r08/trace.csv"
assert (
    hashlib.sha256(trace.read_bytes()).hexdigest()
    == "d906af9e0ba5c418ca1c37b1c4f0e70e72275681054f20991c44bcba8205bd9c"
)
notes = []
counts = {}
for values in csv.reader(trace.read_text().splitlines()):
    frame, kind, track, key, vel, status = map(int, values)
    if kind != -1 or frame >= 786429:
        continue
    assert track == 0 and status in [128, 144]
    counts[frame // 48] = counts.get(frame // 48, 0) + 1
    notes.append(f"{{{frame},{key},{vel}}}")
assert len(notes) == 80 and max(counts.values()) <= 2
(b / "score.inc").write_text(",\n".join(notes))
(b / "compact.inc").write_text(
    ",".join(str(round(0.9 * 32768 * math.sin(math.tau * i / 256))) for i in range(256))
)
(b / "pitch.inc").write_text(
    ",".join(
        str(round((2**32) * 440 * 2 ** ((i - 69) / 12) / 48000)) for i in range(128)
    )
)
settings = b / "lua/build-r69/score/r47/fixtures/settings.jsonl"
assert json.loads(settings.read_text().splitlines()[0])["saved"] == "play"


def replace(file, old, new):
    s = file.read_text()
    assert s.count(old) == 1, old
    file.write_text(s.replace(old, new))


# Keep the R43 adapter’s UART0 path and Lua consoles on core 1. Core 0
# services USB independently. It owns the position of the digital return.
a = p / "adapter.cpp"
replace(a, '#include "adapter.hpp"', '#include "adapter.hpp"\n#include "port.hpp"')
replace(a, "tud_cdc_write_available()", "port::space()")
replace(a, "tud_cdc_write(data, n)", "port::write(data, n)")
replace(a, "tud_cdc_write_flush();", "{}")
s = a.read_text()
a.write_text(
    s[: s.index("  // Core 0 owns both")]
    + "  port::advance();\n"
    + s[s.index("#endif\n  if (station.openMask)") :]
)
record = b / "lua/r69/record.cpp"
replace(
    record,
    "void install(lua_State *L) {",
    """// The only saved baseline in this test is R47's immutable fixture.
// No SD interface, persistent settings transaction or Save callback.
static int storage(lua_State *L) {
  lua_pushliteral(L, "ramOnly");
  lua_pushliteral(L, "play");
  lua_pushstring(L,owner().read().settings.start==mini::RecordStart::Play ? "clean" : "dirty");
  lua_pushinteger(L,0);
  lua_pushliteral(L,"mediaClosed");
  return 5;
}
void install(lua_State *L) {""",
)
replace(
    record, '{"recordStart", start}', '{"storage", storage}, {"recordStart", start}'
)
replace(
    p / "CMakeLists.txt",
    "target_sources(lua_probe PRIVATE usb/serial.cpp)",
    """target_sources(lua_probe PRIVATE ${R84}/device.cpp)
  target_include_directories(lua_probe PRIVATE ${R84} ${R84}/../build/r84 ${R84}/../ensemble/dsp-vm/include ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(lua_probe PRIVATE PICO_USE_STACK_GUARDS=1)
  target_link_libraries(lua_probe PRIVATE hardware_watchdog)""",
)
replace(
    p / "usb/tusb_config.h",
    "#if !MM_CDC_ONLY",
    '#if MM_CDC_ONLY\n#include "capture.h"\n#else',
)
# The generic 03h flash path produced a >2 ms packet under contention.
# Keep the worker, USB scheduling and SoftKeys in SRAM. Retain the SDK's
# existing linker layout and 8 KiB guarded primary stack.
replace(
    p / "CMakeLists.txt",
    'file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lua_probe.ld"',
    '''string(REPLACE "EXCLUDE_FILE(*libgcc.a:" "EXCLUDE_FILE(*device.cpp.o *usbd.c.o *audio_device.c.o *tusb_fifo.c.o *cdc_device.c.o *libgcc.a:" layout "${layout}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lua_probe.ld"''',
)
