"""Repackage the locally staged R181 and R168 pages without changing their sources."""
from pathlib import Path
src=Path('/mnt/data/Crossing-1.5/R181')
out=Path('build/Studio-Live')
out.mkdir(parents=True,exist_ok=True)
usb=Path('../../usb-descriptors')
board=(usb/'r168/board.js').read_text()
control=(usb/'studio/console.js').read_text()
terminal=(usb/'studio/terminal.js').read_text()
def span(s,a,b,new):
 i=s.index(a);j=s.index(b,i)
 return s[:i]+new+s[j:]
def piece(s,a,b):
 i=s.index(a)
 return s[i:s.index(b,i)]
for name,base in [('Studio.html',src/'Studio.html'),('Classic.html',src/'Classic.html')]:
 s=base.read_text()
 for a,z in [('  bind("board", async () => {','    await port.open({'),('    } else if (/^[\\w -]+','    $("board").textContent = "Disconnect board"')]:
  if 'bind("board"' in a:
   part=piece(board,'  const terminal = document.createElement',z)
  else:part=piece(board,a,z)
  s=span(s,a,z,part)
 if name=='Classic.html':
  s=s.replace('Play sample','Browser preview').replace('Studio 1.5 ↗','Browser player ↗').replace('▶ Simulate Pico','▶ Simulate Pico (browser)')
  z='      await port.open({ baudRate: 115200 });'
  s=span(s,'      port = await navigator.serial.requestPort({',z,piece(control,'      port = await navigator.serial.requestPort();',z))
 s=s.replace('function crossingBoard($, slot, program) {',terminal+'\nfunction crossingBoard($, slot, program) {')
 s=s.replace('For PiZero, WeAct, RP2040-Zero or YD running Crossing v1.', 'For Crossing Live and v1 boards. Use Serial terminal for any other serial device.')
 assert 'usbVendorId: 0xcafe' not in s and 'window.openMidiTerminal = async' in s
 (out/name).write_text(s)
for n in ['Guide.html','LICENSE','NOTICE.txt','NOTICES.txt','GPL-2.txt']:
 (out/n).write_bytes((src/n).read_bytes())
