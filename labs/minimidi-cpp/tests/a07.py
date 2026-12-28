"""Run from the lab root. Keep blind answers unchanged and test both rejection states."""
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile

with zipfile.ZipFile('web/demo/windows-demo.zip') as archive:
    for name in archive.namelist():
        assert archive.read(name) == Path(name).read_bytes(), name

full, declaration, mix = re.findall(r'^```cpp\n(.*?)^```', Path('evidence/A06.md').read_text(), re.M | re.S)
with tempfile.TemporaryDirectory(dir='.') as tmp:
    subprocess.run(['tar', 'xzf', 'web/miniMIDI.tar.gz', '-C', tmp], check=True)

    def replay(code):
        exe = Path(tmp)/'reader'
        subprocess.run(['c++', '-std=c++17', '-I'+tmp+'/miniMIDI/include',
                        '-x', 'c++', '-', '-o', exe], input=code, text=True, check=True)
        return subprocess.check_output([exe], text=True)

    assert replay(full) == '0\n'
    assert replay('#include <minimidi/windows.hpp>\nint main(){\n' + declaration + '''
    minimidi::Pcm storage[8]{};
    static_assert(sizeof storage == 512 && decltype(track)::history == 5);
    if (!track.prepare(storage)) return 1;
    ''' + mix + '''
    if (!track.read(1) || track.read(1)->sample[0] != 8000) return 2;
    auto first = track.borrow(1);
    if (!first.data || !track.complete(first.ticket, false)) return 3;
    if (track.complete(first.ticket, true) || !track.edit(1)) return 4;
    if (track.read(1)->sample[0] != 8000) return 5;
    auto second = track.receive(1);
    if (!second.data || track.complete(first.ticket, true) || track.read(1)) return 6;
    if (!track.complete(second.ticket, false) || track.read(1)->sample[0]) return 7;
    }''') == ''

    program, add = re.findall(r'^```cpp\n(.*?)^```', Path('evidence/A10.md').read_text(), re.M | re.S)
    assert replay(program) == '9000\n'
    assert replay('''#include <minimidi/windows.hpp>
    int main() {
        minimidi::Pcm storage[8]{};
        minimidi::Track<minimidi::Pcm, 8, 2> track;
        if (!track.prepare(storage)) return 1;
    ''' + add + '''
        if (!track.read() || track.read()->sample[0] != 12000) return 2;
        if (!track.read(-5) || !track.read(2) || track.read(-6) || track.read(3)) return 3;
    }''') == ''
print('A06 and A10 readers, idle and active duplicate, and ZIP parity passed')
