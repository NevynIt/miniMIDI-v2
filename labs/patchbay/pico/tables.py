"""Only the build host needs trigonometry. The board reads Q15 tables."""
import math
from pathlib import Path
import sys

def array(name, kind, words):
    return f'constexpr {kind} {name}[]={{\n' + ',\n'.join(
        ','.join(map(str, words[i:i+12])) for i in range(0,len(words),12)
    )+'\n};\n'

sine = [round(math.sin(math.tau * n / 1024) * 32767) for n in range(1024)]
tuning = [round(440*2**((n-69)/12)*2**32/48000) for n in range(128)]
Path(sys.argv[1]).write_text(array('sine', 'int16_t', sine)+array('increments','uint32_t',tuning))
