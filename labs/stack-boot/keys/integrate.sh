set -e
d=/mnt/data/Crossing-1.5
python3 ../r177/adapt.py
cd build/work
cp -r $d/R178/runtime/. inputs/common/runtime/
cp $d/R179/medium.hpp build/rp/
sed -i '/add_subdirectory/i add_compile_definitions(CROSSING_SMALL MM179_PAGES=2)' CMakeLists.txt
b=build/rp
sed -i '/^static bool save/,$d;s/disk\[2048\]/disk[98304]/;1i#include "banks.hpp"\n#include "medium.hpp"\n#include <new>' $b/stick.hpp
cat ../../media.inc >>$b/stick.hpp
sed -i 's/return 2048;/return 98304;/' $b/fake.hpp
sed -i "s/if (io.devices.get(drive)/if (!stick::loaded \&\& io.devices.get(drive)/" $b/auto.hpp
sed -i '/    if (!r.roles/i\    if(stick::loaded \&\& (!stick::live() || stick::medium.fault || crossing::fault)){r.panic();failed=true;phase=Fault;return;}\n    if(io.drive.valid \&\& !stick::loaded \&\& !failed){if(iso.mode || !stick::load(r)){r.panic();failed=true;phase=Fault;return;}}' $b/auto.hpp
sed -i '/def call/i for k in ["mutex_enter_blocking","mutex_exit"]: c.mem_write(sym[k],bytes.fromhex("7047"))' emulate.py
sed -i 's/programs=%u\/3 voices=%u\/6/programs=%u\/20 voices=%u\/12/g;s/pages \* 10/rig.capacity * 10/g;s/> pages/> rig.capacity/g;s/rig.mute();/rig.quiet=true;/;s/p.enabled = true;/rig.quiet=false; p.enabled = true;/' console.hpp
sed -i 's/bool writeSong{}/unsigned choose=0,capacity=pages; bool quiet=false; bool writeSong{}/; /if(k==103.*91/i\                if(k==102 \&\& r.p.graph.muted() \&\& e.a>=48 \&\& e.a<=53){if((e.status\&240)==144 \&\& e.b)r.choose=e.a-47;return true;}
/bool ok = p.render/a\    if(quiet) memset(block,0,4*n);
' rig.hpp
sed -i '/loaded=true;/a\  r.capacity=1000;' $b/stick.hpp
sed -i '/if (r.writeSong)/i\      if(r.choose){\n        if(phase!=Read){phase=Read;return;}\n        failed=!stick::loaded || !stick::load(r,r.choose-1);\n        r.choose=0; r.p.panic();\n      }
s/!stick::live()/!stick::usable || !stick::live()/
s/if (io.drive.pending)/if (io.drive.pending || (!stick::loaded \&\& cycles<50))/
' $b/auto.hpp
sed -i 's/unsigned choose=0/Frame offset{}; unsigned choose=0/;s/io.poll(p.frame())/io.poll(offset+p.frame())/;s/wire.render(f,/wire.render(offset+f,/;s/io.now = p.frame()/io.now = offset+p.frame()/;s/wire.feedback(t, {p.frame()/wire.feedback(t, {offset+p.frame()/;s/wire.panic(p.frame())/wire.panic(offset+p.frame())/;s/wire.resume(p.frame())/wire.resume(offset+p.frame())/' rig.hpp
sed -i 's/player.frame() >= paintAt/rig.offset+player.frame() >= paintAt/;s/paintAt = player.frame()/paintAt = rig.offset+player.frame()/' main.cpp
python3 ../../keys.py
if [[ ${SWAP:-} == 1 ]]; then python3 ../../swap.py; fi
if [[ ${FULL:-} == 1 ]]; then python3 ../../full.py; fi
