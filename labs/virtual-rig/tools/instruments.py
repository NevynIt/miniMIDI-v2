"""Pack the upstream rack examples into constant images, off the audio path."""
from pathlib import Path
import subprocess as sp
import re, json, math

dsp = Path('../dsp-vm')
programs = [
    ('keys', 'Twin Pluck', 'Paired oscillators', 'Six voices · bright attack and a falling overtone'),
    ('glass', 'Glass Tide', 'FM keys', 'Six voices · two operators with a tunable ratio'),
    ('prism', 'Prism', 'FM tines', 'Two voices · shimmering five-operator bells'),
    ('ensemble', 'Ensemble', 'Motion pad', 'Six voices · shared tremolo and a soft attack'),
    ('duo', 'Duo', 'Sine duet', 'Two voices · pure tone with an ADSR envelope'),
    ('harmony', 'Harmony', 'Chord engine', 'Six voices · MIDI harmony playing FM chimes'),
    ('split', 'Split', 'Split keys', 'Three voices below C4 and three above'),
    ('highest', 'Crown', 'Top note', 'Plays the highest attack in each block'),
    ('strum', 'Strum', 'Rhythm strings', 'Hold APC keys and tap pads, or patch a drum track to play the chord.'),
    ('kit', 'Night Train', 'Drum kit', 'Four percussion voices · kick, clap, hats and rim'),
]
parts, headers, catalog = [], [], []
for key, name, family, desc in programs:
    knobs = []
    if key != 'kit':
        rack = (dsp / ('studio' if key == 'glass' else 'examples') / (key+'.rack')).read_text()
        # The rig selects source and channel in its patchbay.
        rack = re.sub(r'(@instrument .+ oldest) \d+ \d+',r'\1 0 0',rack)
        for line in rack.splitlines():
            args = line.split(';')[0].split()
            if len(args) >= 8 and args[0] == '.param' and args[7].isdigit():
                cc = int(args[7])
                if any(c[0] == cc for c in knobs): continue
                lo, hi, initial = map(float,args[3:6])
                if args[8:] == ['log']:
                    lo, hi, initial = map(math.log, (lo, hi, initial))
                knobs.append([cc, args[1].replace('_',' ').capitalize(),round(127*(initial-lo)/(hi-lo))])
        text = Path('build') / (key+'.rack')
        output = text.with_suffix('.dvr')
        text.write_text(rack)
        sp.run(['build/compiler/cli','pack',text,output],check=True)
        headers.append('constexpr uint8_t '+key+'[] = {'+','.join(map(str, output.read_bytes()))+'};')
        parts.append('std::span<const uint8_t>('+key+')')
    catalog.append(dict(key=key, name=name, family=family, description=desc, knobs=knobs))
Path('build/bank.hpp').write_text('\n'.join(headers)+'\nconstexpr std::span<const uint8_t> bank[] = {'+', '.join(parts)+'};\n')
Path('web/lib/bank.js').write_text('export const bank = '+json.dumps(catalog,ensure_ascii=False,indent=2)+'\n')
