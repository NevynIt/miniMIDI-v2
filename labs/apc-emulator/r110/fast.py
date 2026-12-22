"""Place the 1 ms audio path and the USB transfer path into SDK startup RAM."""
import subprocess,sys,re
cmd=sys.argv[1:]
subprocess.run(cmd,check=True)
out=cmd[cmd.index('-o')+1]
if not out.endswith(('main.cpp.o','player.cpp.o','transport.cpp.o','engine.cpp.o','editor.cpp.o','pio_usb_host.c.o','pio_usb.c.o','time.c.o')):sys.exit()
flags=[]
for row in subprocess.check_output(['arm-none-eabi-objdump','-h',out],text=True).splitlines():
    f=row.split()
    if not f or not f[0].isdigit():continue
    name=f[1]
    if not name.startswith(('.text.','.rodata.')):continue
    if out.endswith('main.cpp.o'):
        if not re.search(r'(Panel(4lost|5focus|7setPage|10toggleClip)|Channel6submit|Engine5input|travel4lock|Panel5event|live6midiFX|Music[0-9]|samples6Player|r1056Answer|travel6render|travel5drain|live1366Engine4tick|live1365music|samples6update|r102_frame_done|wrap_hcd_event_handler|Panel4lamp|r99[0-9])',name):continue
    if out.endswith('editor.cpp.o') and not re.search(r'(head|transport|Midi)',name):continue
    if out.endswith('engine.cpp.o') and not re.search(r'(begin|copy|sum|send|process|run|push|activate)',name):continue
    if out.endswith('transport.cpp.o') and not re.search(r'(nextWake|advanceClocks|position|advance|tempo|transport|stop|play|request|execute)',name):continue
    if out.endswith('time.c.o') and 'irq_handler' not in name:continue
    flags.extend(['--rename-section',name+'=.time_critical'+name])
if flags:subprocess.run(['arm-none-eabi-objcopy',*flags,out],check=True)
