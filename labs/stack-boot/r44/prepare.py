"""Generate one resident around pinned R41 boot and R73 UART sources."""
from pathlib import Path
import os, sys, hashlib, subprocess
b=Path('build')
def pin(name):
    return subprocess.check_output(['git','show','01861f2a89bc:labs/stack-boot/r41/full/'+name])
def digest(buf):
    return hashlib.sha256(buf).hexdigest()
sampler=pin('results/candidate.bin')
assert digest(sampler)=='83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934'
if sys.argv[1:]==['pack']:
    binary=(b/'resident.bin').read_bytes()
    assert 0x174000<len(binary)<0x1f0000
    assert not any(binary[4096:0x174000])
    upper=binary[0x174000:]
    v1=Path('../r40/build/voice1.bin').read_bytes()
    assert len(v1)==4096
    for role in 'ABC':
        base=binary[:4096].ljust(32768,b'\xff')+(sampler[:16384] if role=='A' else v1.ljust(16384,b'\xff'))
        (b/(role+'.bin')).write_bytes(base)
        print(role,digest(base))
    upper=upper.ljust((len(upper)+4095)//4096*4096,b'\xff')
    (b/'upper.bin').write_bytes(upper)
    print('upper',len(upper),digest(upper))
    sys.exit()
def swap(s,old,new,n=1):
    assert s.count(old)==n,old
    return s.replace(old,new)
ld=(Path(os.environ['PICO_SDK_PATH'])/'src/rp2_common/pico_crt0/rp2040/memmap_default.ld').read_text()
ld=swap(ld,'KEEP (*(.reset))','KEEP (*(.reset))\n    } > FLASH\n    .body 0x10174000 : {')
(b/'sparse.ld').write_text(ld)
common=pin('common.hpp').decode()
(b/'common.hpp').write_text(swap(common,'void publish(const char *s) {','void publish(const char *s) {\n  if(update42::capture(s)) return;'))
s=pin('loader.cpp').decode()
s='#include "wire.hpp"\n#include "hardware/clocks.h"\n'+s
s=swap(s,'bool witness, active','char mode, source;\nbool witness, active')
s=swap(s,"if (cmd == 'D' && active && n == Max)", "if (cmd == 'D' && active && source == mode && n == Max)")
s=swap(s,'  if (n != sizeof offer + 4',"""  if ((cmd=='B'||cmd=='P') && n==sizeof offer+5 && strchr("UIT",packet[n-3]) && packet[n-3] && !active && !verified) {
    mode = packet[n-3];
    --n;
  } else if (cmd=='B'||cmd=='P') return publish("DENIED");
  if (n != sizeof offer + 4""")
s=swap(s,'unsigned service(','''#include "uart.inc"
void sectorHandler(uint8_t *p,unsigned n) {
  if(n!=Max||p[2]!='D') return publish("DENIED");
  memcpy(packet,p,n);
  source='T';
  serve(n);
}
unsigned service(''')
s=swap(s,'    unsigned n = receive();',"""    update42::poll();
    if (!witness) uart_request();
    source='I';
    unsigned n = receive();""",2)
s=swap(s,'void say(const char *text) {','''bool approved;
void say(const char *text) {
  if(!strcmp(text,"VERIFIED")) approved=true;''')
s=swap(s,'last > 15000000','last > (verified ? 120000000u : 15000000u)')
s=swap(s,'  serial++;',"""  if (cmd=='P'||cmd=='B') {packet[n-2]=mode; ++n;}
  serial++;""")
s=swap(s,'  seal(packet, n);',"""  seal(packet, n);
  if(cmd=='D' && mode=='T') return update42::send(1,packet,n,false);""")
s=s[:s.index('void controller()')]+'#include "console.inc"\n'+s[s.index('int main()'):]
s=swap(s,'  watchdog_enable(1800, false);','  watchdog_enable(1800, false);\n  set_sys_clock_khz(120000,true);')
s=swap(s,'  pins();',"""  pins();
  update42::init(yd::roles[strap].tx_lane,sectorHandler);
  if (strap!=1) {
    gpio_pull_up(1);
    gpio_set_function(0,GPIO_FUNC_UART);
    gpio_set_function(1,GPIO_FUNC_UART);
    uart_init(uart0,115200);
  }""")
(b/'main.cpp').write_text(s)
u=Path('../r73/uart.inc').read_text()
(b/'uart.inc').write_text(swap(u,'  serve(n);',"""  if(n!=Max || packet[2]!='D') return;
  source='U';
  serve(n);"""))
