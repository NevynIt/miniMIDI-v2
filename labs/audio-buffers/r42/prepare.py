"""Generate adapters against pinned loader sources without modifying Stack Boot."""

from pathlib import Path
import hashlib
import sys
import struct

b = Path(__file__).resolve().parents[1] / "build/r42"
up = b / "up"
gen = b / "gen"
control = up / "r40"
full = up / "r41/full"
sha = lambda data: hashlib.sha256(data).hexdigest()
sampler = (full / "results/candidate.bin").read_bytes()
v1, v2 = [(control / f"build/voice{v}.bin").read_bytes() for v in (1, 2)]
assert v2 == (control / "results/voice2.bin").read_bytes()
assert sha(v2) == "483193d67c806e0e281377d9d5ca9012a8fdded3794db3ddb6ca2a0089cf42da"
assert (
    len(sampler) == 1458176
    and sha(sampler)
    == "83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934"
)

if sys.argv[1:] == ["pack"]:
    code = (b / "pico/resident.bin").read_bytes()
    assert len(code) <= 32764
    print("shared code", len(code), sha(code))
    for mode, source, tag in [
        ("control", v1 + b"\xff" * 8192 + v2, 1),
        ("full", sampler[:16384], 2),
    ]:
        for role in "ABC":
            blob = (
                code.ljust(32764, b"\xff")
                + struct.pack("<I", 0x42000000 + tag)
                + (source if role == "A" else v1 + b"\xff" * 12288)
            )
            assert len(blob) == 49152
            (b / f"{mode}-{role}.bin").write_bytes(blob)
            print(mode, role, sha(blob))
    sys.exit()

(full / "build").mkdir(exist_ok=True)
(full / "build/candidate.bin").write_bytes(sampler)
(gen / "digest.h").write_text(
    f'#define HASH "{sha(sampler)}"\n#define PREFIX "{sha(sampler[:352*4096])}"\n'
)
steps = ",".join(
    str(round(2**32 * 440 * 2 ** ((k - 69) / 12) / 48000)) for k in range(21, 109)
)
(gen / "increments.h").write_text(
    "#include <stdint.h>\nconstexpr uint32_t steps[]={" + steps + "};\n"
)


def replace(s, old, new, n=1):
    assert s.count(old) == n, old
    return s.replace(old, new)


def publish(s):
    return replace(
        s,
        "void publish(const char *s) {",
        "void publish(const char *s) {\n  if (update42::capture(s)) return;",
    )


def resident(path, name):
    text = replace(path.read_text(), "int main() {", f"int run_{name}() {{")
    return '#include "wire.hpp"\n' + text


(gen / "control.cpp").write_text(resident(control / "resident.cpp", "control"))
s = publish((up / "r41/bus.inc").read_text())
# Keep the original final-page receipt logic on the data path only.
dup = s[s.index("  // A lost") : s.index("void init_pins()")]
s = s.replace(
    dup,
    """  if (*line != 'P') command(line);
}
void pageHandler(uint8_t *p, unsigned n) {
  if (n != 518 || p[2]!='P' || nibble(p[3])<0 || memchr(p+2,0,n-4))
    return publish("DENIED");
  p[n-2]=0;
  auto line=reinterpret_cast<char *>(p+2);
""" + dup,
)
s = replace(
    s,
    "void poll_bus(unsigned pitch) {",
    "void poll_bus(unsigned pitch) {\n  update42::poll();",
)
s = replace(
    s, "void start_bus() {", "void start_bus() {\n  update42::init(1,pageHandler);"
)
s = replace(
    s,
    "  init_pins();\n  if (strap == 1)",
    "  init_pins();\n  update42::init(strap?2:0,nullptr);\n  if (strap == 1)",
)
s = replace(
    s,
    "void request(const char *line) {",
    "void request(const char *line) {\n  if (update42::injectCommand(line)) return;",
)
s = replace(
    s,
    "    seal(packet, size);",
    """    seal(packet, size);
    if (page) return update42::send(dst==Target?1:2,packet,size,true,
        *line=='X'?update42::Fault::Exhaust:(*line=='L'?update42::Fault::Suppress:update42::Fault::None));""",
)
(gen / "bus.inc").write_text(s)
s = publish((full / "common.hpp").read_text())
s = replace(
    s, "  serial = packet[0]", "  if (packet[2]=='D') return 0;\n  serial = packet[0]"
)
(gen / "common.hpp").write_text(s)
s = resident(full / "loader.cpp", "full")
s = replace(
    s,
    "unsigned service(",
    """void sectorHandler(uint8_t *p, unsigned n) {
  if (n!=Max || p[2]!='D') return publish("DENIED");
  memcpy(packet,p,n);
  serve(n);
}
unsigned service(""",
)
s = replace(
    s,
    "    unsigned n = receive();",
    "    update42::poll();\n    unsigned n = receive();",
    2,
)
s = replace(
    s,
    "  pins();",
    "  pins();\n  update42::init(yd::roles[strap].tx_lane,sectorHandler);",
)
s = replace(
    s,
    "  seal(packet, n);",
    """  seal(packet, n);
  if (cmd=='D') return update42::send(addr==0x31?1:2,packet,n,false);""",
)
(gen / "large.cpp").write_text(s)

# Use the original control acceptance sequence and journal checks. Only
# add four explicit fault cases during the deliberately denied transaction.
trial = (up / "r41/run.py").read_text()
trial = trial[trial.index("def exercise(") : trial.index("def readback(")]
trial = replace(
    trial,
    "            if name=='retry' and i==4:",
    """            if name=='deny' and i<4:
                ask(('!lost','!dup','!crc','!cut')[i],'SET')
                ask(f'BP{i:x}','2 ACK')
            elif name=='retry' and i==4:""",
)
(gen / "trial.py").write_text("from run import g, check, IDS, B, time\n" + trial)
