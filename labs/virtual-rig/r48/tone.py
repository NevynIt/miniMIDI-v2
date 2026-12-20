"""Generate one shared 256-sample signed table and phase increments for 48 kHz."""
import math
from pathlib import Path

sine = [round(32767 * math.sin(i*math.tau/256)) for i in range(256)]
steps = [round(2**32 * 440 * 2**((key-69)/12) / 48000) for key in range(128)]
Path('../build/r48/tone.inc').write_text(
    'inline constexpr int16_t sine[] = {' + ','.join(map(str, sine)) + '};\n' +
    'inline constexpr uint32_t increments[] = {' + ','.join(map(str, steps)) + '};\n')
