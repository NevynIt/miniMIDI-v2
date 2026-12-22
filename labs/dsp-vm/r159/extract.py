"""Use the production interpreter's arithmetic and pitch constants verbatim."""
from pathlib import Path
src = Path('src/vm.cpp').read_text()
out = Path('build-r159')
pitch = src[src.index("static constexpr auto usbPitch"):].split("#endif")[0]
(out/'pitch.inc').write_text(pitch)
cases = []
for first, after in [('mov','slot'), ('abs','idiv'), ('shl','inc'), ('sample','tune'), ('noise','native')]:
    a = src.index('  case Op::' + first + ':')
    b = src.index('  case Op::' + after + ':',a)
    cases.append(src[a:b])
(out/'dispatch.inc').write_text(''.join(cases))
