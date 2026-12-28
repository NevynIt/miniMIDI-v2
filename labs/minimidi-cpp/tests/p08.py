"""Replay the private reader's fences against the actual download. Run from lab root."""
from pathlib import Path
import re
import subprocess as sp
import tempfile

def fences(path):
    return re.findall(r'^\x60{3}cpp\n(.*?)^\x60{3}', Path(path).read_text(), re.M | re.S)

with tempfile.TemporaryDirectory(dir='.') as tmp:
    root = Path(tmp)
    sp.run(['tar', 'xzf', 'web/miniMIDI.tar.gz', '-C', tmp], check=True)
    for header in Path('include/minimidi').glob('*.hpp'):
        assert header.read_bytes() == (root/'miniMIDI'/header).read_bytes() == (Path('web')/header).read_bytes()

    def run(code):
        exe = root/'program'
        sp.run(['c++', '-std=c++17', '-I'+str(root/'miniMIDI/include'),
                '-x', 'c++', '-', '-o', exe], input=code, text=True, check=True)
        return sp.check_output([exe], text=True)

    full, declaration, mix = fences('evidence/P07.md')
    assert run(full) == '12000\n'
    assert run('#include <minimidi/windows.hpp>\nint main(){\n' + declaration + '''
    static_assert(decltype(track)::history == 5);
    minimidi::Pcm a[8]{};
    if (!track.prepare(a)) return 1;
    ''' + mix + '''
    if (!track.read() || track.read()->sample[0] != 12000) return 2;
    if (!track.read(-5) || !track.read(2) || track.read(-6) || track.read(3)) return 3;
    auto loan = track.borrow(0);
    if (!loan.data || !track.complete(loan.ticket,false) || track.read()->sample[0]!=12000) return 4;
    auto write = track.receive(0);
    if (!write.data || track.complete(loan.ticket,true) || track.read()) return 5;
    if (!track.complete(write.ticket,false) || track.read()->sample[0]) return 6;
    if (track.complete(write.ticket,true)) return 7;
    }''') == ''
    for code in fences('documentation/guides/play.md') + [Path('documentation/windows.cpp').read_text()]:
        print('guide', repr(run(code)))
    print('Reader replay passed')
