from pathlib import Path
import sys

with Path(sys.argv[1]).open("w") as out:
    for name in sorted(sys.argv[2:]):
        p = Path(name)
        code = p.read_text()
        assert ')mmsrc"' not in code
        out.write('{"/flash/' + p.name + '", R"mmsrc(' + code + ')mmsrc"},\n')
