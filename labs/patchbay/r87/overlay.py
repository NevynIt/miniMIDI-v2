"""Price one graph, one FM table and both boot configurations in the R08 image."""
from pathlib import Path
import shutil
import subprocess as sp

out = Path('../build-r87').resolve()
u = out / 'full/labs/usb-descriptors'
dest = u / 'ensemble/patchbay'
rev = '68a258cb8d291e708386e02ea72895a77140dd26'


def original(rel):
    return sp.check_output(['git', 'show', rev + ':labs/usb-descriptors/' + rel], text=True)


def edit(rel, *pairs):
    text = original(rel)
    for old, new in pairs:
        assert text.count(old)==1, (old, rel)
        text=text.replace(old,new)
    (u / rel).write_text(text)


shutil.copyfile('../src/engine.cpp', dest / 'src/engine.cpp')
shutil.copyfile(out/'include/patchbay/engine.hpp', dest / 'include/patchbay/engine.hpp')
for path in ('stock.hpp','stock.cpp','target.cpp'):
    shutil.copyfile(path, dest / path)
for name, accessor in [('vm','dsp::Phase pitch(unsigned key) { return dsp::usbPitch[key]; }'),
                       ('native','dsp::Sample fm(dsp::Phase p) { return dsp::wave(p); }')]:
    path = 'ensemble/dsp-vm/src/'+name+'.cpp'
    (u/path).write_text(original(path)+'\nnamespace starter { '+accessor+' }\n')
edit('studio/band.cpp', ('namespace {','patchbay::Engine &studioGraph();\nnamespace {'),
     ('patchbay::Engine rig;', ''))
(u/'studio/band.cpp').write_text((u/'studio/band.cpp').read_text().replace('rig.', 'studioGraph().'))
dirs = [out/'usb-descriptors',out/'usb-descriptors/build/r79',out/'dsp-vm/r64',out]
flags = 'PATCHBAY_FIXED16=1'
(u/'firmware/CMakeLists.txt').write_text(original('firmware/CMakeLists.txt')+'''
target_sources(mm_usb PRIVATE "${band}/patchbay/stock.cpp" "${band}/patchbay/target.cpp")
set_source_files_properties("${band}/patchbay/stock.cpp" "${band}/patchbay/target.cpp"
    "${band}/patchbay/src/engine.cpp" PROPERTIES COMPILE_OPTIONS -Os)
target_compile_definitions(mm_usb PRIVATE '''+flags+''')
target_include_directories(mm_usb PRIVATE '''+' '.join(map(str,dirs))+''' "${CMAKE_BINARY_DIR}/dsp-core")
target_link_options(mm_usb PRIVATE -Wl,-u,stockBoot,-u,stockPlug,-u,stockBlock)
''')
edit('Makefile',('test-studio: studio-pack','test-studio:'),
     ('tests/integrated.cpp studio/engine.cpp',
      ' '.join('-I'+str(p) for p in dirs)+' -DR87_SIM -D'+flags.replace(' ',' -D')+
      ' ensemble/patchbay/stock.cpp ensemble/patchbay/target.cpp tests/integrated.cpp studio/engine.cpp'))
edit('tests/integrated.cpp', ('int main() {','void exerciseStock();\nint main() {\n    exerciseStock();'))
