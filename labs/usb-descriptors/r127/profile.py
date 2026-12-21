"""Specialize the lab generator for a single bridge cable with no disk or host."""
import json
from pathlib import Path
import subprocess
import sys

out = Path(sys.argv[1])
role = sys.argv[2]
assert role in ("A", "C")
p = json.loads(subprocess.check_output([out.parent / "profile", "--midi", "1", "2",
                                        f"R127 bridge {role}", f"From {role}"]))
assert not p["errors"]
d, c = p["device"], p["config"]
assert c[-23:-15] == [9, 4, 7, 0, 2, 8, 6, 80]
del c[-23:]
c[2:5] = [len(c) & 255, len(c) >> 8, 7]
d[10:12] = [ord(role), 0x71]  # dedicated lab PID per role
ep = {}
i = 0
while i < len(c):
    assert c[i] > 1
    if c[i + 1] == 5:
        ep[c[i + 2]] = c[i + 4] + (c[i + 5] << 8)
    i += c[i]
assert i == len(c)
assert ep == {129:196, 2:196, 130:4, 131:8, 4:64, 132:64, 5:64, 133:64}
print(f"{role} {len(c)} B config, {len(ep)} EP directions, {p['periodic_ns']} ns, {p['dpram']-2*128} B DPRAM estimate")
prefix = p["header"].split("static const uint8_t device_bytes")[0]
with (out / "profile.h").open("w") as f:
    f.write(prefix)
    for name, data in [("device_bytes", d), ("desc_fs_configuration", c)]:
        print("static const uint8_t " + name + "[]={" + ",".join(map(str, data)) + "};", file=f)
    strings = ",".join(map(json.dumps, p["strings"][:-1]))
    print("static const char* const string_desc_arr[]={" + strings + "};\n#endif", file=f)
(out / "descriptors.bin").write_bytes(bytes(d+c))
