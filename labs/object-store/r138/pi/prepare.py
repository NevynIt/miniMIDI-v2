"""Generate the board integration from the pinned Reed137 handback."""
from pathlib import Path
import os,subprocess,sys,re
b=Path(sys.argv[1])
writer=sys.argv[2]=='stage'
src=b/'labs/stack-boot/r137'
git=subprocess.check_output(['git','rev-parse','--absolute-git-dir'],text=True).strip()
(b/'build').mkdir(exist_ok=True)
subprocess.run([sys.executable,'-B',src/'prepare.py'],cwd=b,env={**os.environ,'GIT_DIR':git},check=True)
link=b/'build/link.c'
link.write_text('void file_idle(void);\n'+link.read_text().replace('        service_tick();','        file_idle();\n        service_tick();').replace('build=Reed137','build='+('Save138' if writer else 'Files138')))
config=b/'ffconf.h'
config.write_text(re.sub(r'#define FF_FS_READONLY\s+0','#define FF_FS_READONLY '+str(int(not writer)),config.read_text()))
s=(src/'card.c').read_text()
s=s.replace('static uint8_t x(','''static uint32_t speed;
static uint16_t crc16(const uint8_t *p, unsigned n);
static uint8_t crc7(unsigned n, uint32_t a) {
    uint8_t packet[5]={64+n,a>>24,a>>16,a>>8,a};
    unsigned r=0;
    for(unsigned i=0;i<5;i++){
      r ^= packet[i];
      for(unsigned j=0;j<8;j++)r=(r<<1)^((r&128)?0x12:0);
    }
    return r|1;
}
static uint8_t x(''')
s=s.replace('x(n == 0 ? 0x95 : n == 8 ? 0x87 : 1);','x(crc7(n,a));')
s=s.replace('unsigned rate = spi_set_baudrate(spi0, 4000000);','unsigned rate = speed = spi_set_baudrate(spi0, 21000000);')
start=s.index('      uint16_t crc = 0;')
s=s[:start]+'''      uint16_t crc = crc16(data,512);
'''+s[s.index('      unsigned hi',start):]
s=s.replace('  if (!strcmp(s, "sd"))','''  extern bool file_command(const char*,char*,size_t);
  if(file_command(s,out,cap))return true;
  if (!strcmp(s, "sd"))''')
s=s.replace('bool read_sd(uint32_t lba, uint8_t *data) {',
  '''bool read_sd_yield(uint32_t lba, uint8_t *data,bool (*poll)(void*),void *context) {''')
s=s.replace('    uint8_t token;\n    do {\n      token = x(255);',
  '''    uint8_t token;
    unsigned polls = 0;
    do {
      token = x(255);
      if (token == 255 && poll && !(++polls & 63) && !poll(context)) {
        release();
        return false;
      }''')
s+='''\nbool read_sd(uint32_t lba, uint8_t *data) {
  return read_sd_yield(lba, data, NULL, NULL);
}\n'''
assert '++polls' in s
s+='\n#include "sd_ext.inc"\n'
(b/'sd.c').write_text(s)
