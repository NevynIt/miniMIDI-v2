"""Generate a read-only Atlas diagnostic from the pinned R112 host."""
from pathlib import Path
import hashlib,sys
b=Path(sys.argv[1])
d=Path(__file__).resolve().parents[1]
src=Path('r112')
r=d/'r133'
def change(path,*pairs):
    t=path.read_text()
    for a,z in pairs:
        assert t.count(a)==1,a
        t=t.replace(a,z)
    path.write_text(t)

# Install separately using directed picotool. Keep offsets and lengths in firmware.
data=bytearray()
starts=[]
p=d/'build-r132/folder'
for name in ['manifest.json','ATLAS.IDX']+['Modules/M%03d.ARM'%i for i in range(130)]:
    starts.append(len(data))
    data.extend((p/name).read_bytes())
starts.append(len(data))
(d/'build-r133/atlas.bin').write_bytes(data)
(b/'locations.hpp').write_text('constexpr unsigned pos[]={'+','.join(map(str,starts))+'};\nconstexpr uint8_t expected[]={'+','.join(map(str,hashlib.sha256(data).digest()))+'};\n')
cm=src/'CMakeLists.txt'
s=cm.read_text()
s=s[:s.index(' score.cpp')]+''')
set(d "$ENV{D}")
set(tls "$ENV{PICO_SDK_PATH}/lib/mbedtls")
target_sources(alpha PRIVATE "${tls}/library/sha256.c" "${tls}/library/platform_util.c")
target_include_directories(alpha PRIVATE "${CACHE112}" "${d}/r133" "${d}/r132" "${d}/r35" "${d}/build-r132" "${tls}/include")
'''+s[s.index('target_include_directories'):]
cm.write_text(s.replace('no_flash','copy_to_ram'))
change(b/'cdc.hpp',('miniMIDI R112','miniMIDI R133'))
change(b/'alpha.cpp',('build=R112A','build=R133A'),('PICO_NO_FLASH','!PICO_NO_FLASH'),
       ('#include "rack.hpp"','static void ioPump();\n#include "rack.hpp"'),
       ('int main() {','static void ioPump() { host.poll(); watchdog_update(); if(!paused) drain(); }\nint main() {'),
       ('if (time_us_32() - boot > 1200000000 || outputs(18)', '(void)boot;\n        if (outputs(18)'))
change(b/'preload.hpp',('elapsed >= 2000','elapsed >= 60000'),('reads >= 192','reads >= 20000'),
       ('map_bank(arena, dst, pos, n);','if(!published()) map_bank(arena, dst, pos, n);'))
f=b/'ffconf.h'; f.write_text(f.read_text().replace('#define FF_USE_LABEL\t0','#define FF_USE_LABEL\t1'))
# Never transmit the diagnostic PCM. Exercise stereo packetization with zeros.
path=src/'iso.inc'
s=path.read_text()
s=s[:s.index('    for (unsigned ch')]+'}\n'+s[s.index('void publish'):]
s=s.replace('encode(p,samples);','(void)samples; const int16_t zero[96]={0}; encode(p, zero);')
path.write_text(s)
path=src/'rack.hpp'
s=path.read_text().replace('#include "score.h"\n#include "storage.hpp"','#include "show.hpp"')
s=s.replace('    store::r.active=0;\n','').replace('    score::panic();','    show::stop();')
s=s.replace('!score::idle()', 'show::busy()')
s=s[:s.index('static void song()')]+'''static void init() {init_packets(); show::init();}
static void service() {
    if (opened && (iso.expired || !tud_cdc_connected() || int32_t(time_us_32()-iso.lease)>=0)) close();
    if (opened && iso.muted && show::busy()) show::stop();
    show::service();
}
static bool handle(const char* s) {
    unsigned n,m;
    if (show::handle(s,opened)) return true;
    if (!strcmp(s,"rack")) say("RACK hub=%u drive=%u card=%u profile=%u ready=%u lost=%u",hub,store::drive,card,profile,store::approved,store::lost);
    else if (numbers(s,"open",n,&m)) {
        bool ok=(n==1 || n==3) && begin(n,m);
        say("OPEN ok=%u reason=%u alt=%u",ok,reason,opened);
    } else if(!strcmp(s,"keep") && opened) {
        iso.lease=time_us_32()+400000;
        say("OK mode=%u",iso.mode);
    } else if(!strcmp(s,"iso")) info();
    else if(!strcmp(s,"kill") || !strcmp(s,"panic")) { close(); info(); }
    else return false;
    return true;
}
}
'''
path.write_text(s)
# Preserve MSC transport checks for reads, too.
from msc import protect
protect(b/'tinyusb-next/src/class/msc/msc_host.c')
change(b/'alpha.cpp',('host.poll();\n            rack::service();','host.poll();'),
       ('        console();','        rack::service();\n        console();'),
       ('rev=1 variant=', 'rev=2 mhz=144 variant='))

# Observe the first sample contributed by the new voice in a mixed block.
source=(d/'r132/player.hpp').read_text()
i=source.index('                w.op[10] = n;')
s=source[:i]+"""
                const bool watch=w.key==74 && w.down && !w.env;
                int32_t before[Frames];
                if(watch) memcpy(before,sum,n*sizeof(*sum));
"""+source[i:]
i=s.index('#endif',s.index('                w.op[10] = n;'))+len('#endif')
s=s[:i]+"""
                if(watch) for(unsigned j=0;j<n;++j)
                    if(sum[j]!=before[j]) { newSample=7+j;break; }
"""+s[i:]
(b/'player.hpp').write_text(s.replace('struct Player {','struct Player { unsigned newSample=0;'))
# Keep the R102 lamp cadence alive during the inner R103 transfer wait.
path=b/'alpha.cpp'
s=path.read_text()
begin=s.index('            unsigned before = time_us_32();',s.index('int main()'))
end=s.index('        }\n        rack::service();',begin)
poll=s[begin:end]
s=s[:begin]+'            ioPump();\n'+s[end:]
old='static void ioPump() { host.poll(); watchdog_update(); if(!paused) drain(); }'
assert s.count(old)==1
path.write_text(s.replace(old,'static void ioPump() {\n'+poll+'    watchdog_update();\n}').replace('rev=2 mhz=', 'rev=3 mhz='))
