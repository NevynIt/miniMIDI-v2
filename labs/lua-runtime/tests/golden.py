"""Independent struct and integer oracle. The generated inputs run in both builds."""

from pathlib import Path
import struct
import random
import subprocess as sp

r = random.Random(231)
cases = []
for prefix, marker in (("le:", "<"), ("be:", ">")):
    for _ in range(70):
        vals = [
            r.randrange(-128, 128),
            r.randrange(256),
            r.randrange(-32768, 32768),
            r.randrange(65536),
            r.randrange(-(2**31), 2**31),
            r.randrange(2**32),
            r.randrange(-(2**63), 2**63),
            r.randrange(2**64),
        ]
        vals.extend([r.random() * 5, r.random() * 1e-10])
        blob = struct.pack(marker + "bBhHiIqQfd", *vals)
        vals[7] = str(vals[7])
        cases.append(
            (prefix + "bBhHiIqQfd", "{" + ",".join(map(repr, vals)) + "}", blob)
        )
    for n in [0, 1, 2, 7, 32]:
        b = bytes([n]) + struct.pack(marker + "H", 5 | (17 << 3) | (31 << 8))
        notes = []
        for i in range(n):
            key, delta = r.randrange(128), r.randrange(-900, 900)
            b += struct.pack(marker + "Bh", key, delta)
            notes.append("{key=%d,delta=%d}" % (key, delta))
        cases.append(
            (
                prefix + "'n'B <3:5:5> 'notes'{'key'B 'delta'h}['n']",
                "{n=%d,[2]={5,17,31},notes={%s}}" % (n, ",".join(notes)),
                b,
            )
        )


def program(group):
    return "\n".join(
        'do local fmt=mm.lua.compile("'
        + fmt
        + '");local b=fmt:pack('
        + val
        + ');assert(mm.lua.hex(b)=="'
        + b.hex()
        + '");local t,n=fmt:unpack(b);assert(fmt:pack(t)==b and n==#b+1) end'
        for fmt, val, b in group
    )


for i in range(0, len(cases), 8):
    Path("build/golden.lua").write_text(program(cases[i : i + 8]))
    sp.run(["build/console", "--script", "build/golden.lua"], check=True)
    sp.run(
        [
            "node",
            "-e",
            """require('./build-web/workbench.js')().then(m=>{
      m.cwrap('command','number',['number','string','number'])(0,require('fs').readFileSync('build/golden.lua','utf8'),2);
      for(let i=0;i<500&&m._tick(i,10);i++){}
      if(m._stat(5)||m._stat(0)){console.log(m.UTF8ToString(m._pull(0)));process.exit(1)}
    })""",
        ],
        check=True,
    )
print(len(cases), "independent golden records passed in both runtimes")
