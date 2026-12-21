"""Fetch the two exact local handoffs. No network, submodule or USB access."""
from pathlib import Path
import subprocess as sp

out = Path('../build-r87')
out.mkdir(exist_ok=True)
usb = '97f1ab776e316d091a9bd4c6cc6e510b682b0180'
dsp = '178443a1155736b2960c260080ef30865a5a277e'
vm = 'usb-descriptors/ensemble/dsp-vm'


def extract(rev, *paths):
    data = sp.check_output(['git', '-C', '../../..', 'archive', rev + ':labs', *paths])
    sp.run(['tar', '-xC', out], input=data, check=True)


extract(usb, 'usb-descriptors/usb-host', 'usb-descriptors/r79/fixtures.hpp',
        'usb-descriptors/r79/fixtures.py', 'usb-descriptors/Makefile', 'usb-descriptors/src',
        'probe-hub/docs/results/native.log', 'object-store/r34/discovery.txt')
extract(dsp, 'dsp-vm/r64/starter.hpp', 'dsp-vm/r64/results', vm + '/include', vm + '/tools',
        vm + '/NOTICE.md', vm + '/src/native.cpp', vm + '/src/vm.cpp')
sp.run(['make', '-C', out / 'usb-descriptors', 'build/r79/captures.inc'], check=True)
for script, args in [('table', ('sine.inc', '1', '16')), ('fm_table', ('fm.inc',))]:
    sp.run(['python3', vm + '/tools/' + script + '.py', *args], cwd=out, check=True)

# Link the original two Studio lookup functions without the rest of the interpreter.
# The alternative Compact waveform is never instantiated but starter.hpp parses its size.
src = out / vm / 'src'
wave = (src / 'native.cpp').read_text().split('Sample wave(Phase p) {', 1)[1].split('Phase offset(', 1)[0]
pitch = (src / 'vm.cpp').read_text().split('static constexpr auto usbPitch = ', 1)[1].split('#endif', 1)[0]
(out / 'tables.cpp').write_text('''#include "starter.hpp"
namespace dsp {
static constexpr auto usbPitch = ''' + pitch + 'Sample wave(Phase p) {' + wave + '''
}
namespace starter {
Phase pitch(unsigned key) { return dsp::usbPitch[key]; }
Sample fm(Phase p) { return dsp::wave(p); }
}
''')
packed = (out / 'fm.inc').read_text().strip().split(',\n')
assert len(packed) == 256
(out / 'compact.inc').write_text(','.join(str((int(p[:-1], 16) + 32768) % 65536 - 32768)
                                          for p in packed) + '\n')

# R75 pins both R06 files byte-for-byte. Size only a private header, as Studio
# does. The same patchbay source and the same bounds serve both boot modes.
limits = '''constexpr unsigned maxNodes = 28, maxPorts = 44, maxRoutes = 96, maxInserts = 4, maxFrames = 64,
                   maxEvents = 32, maxDelays = 12;'''
stock = '''constexpr unsigned maxNodes = 4, maxPorts = 19, maxRoutes = 88, maxInserts = 1, maxFrames = 64,
                   maxEvents = 32, maxDelays = 1;'''
header = Path('include/patchbay/engine.hpp')
text = (Path('..') / header).read_text()
assert text.count(limits) == 1
(out / header).parent.mkdir(exist_ok=True, parents=True)
(out / header).write_text(text.replace(limits, stock))
