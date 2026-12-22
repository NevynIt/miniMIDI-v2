"""One source for the HTML index and build record."""
from dataclasses import dataclass

player='1b2d4337a27f7948a8b3abcedb1964254c9f8c37'
requirements='8cd0528288160efd208dc3224f836f8e8f74dd8f'
pins={
165:('mmedia','1fbe727c1d4d7fee2e538ee3e907fd93cbf4a6ae'),
166:('stack-boot','755fecba7b7432e31128d8eefda3cf80d21ad8d6'),
167:('virtual-rig','e844c312f426bbc6e43dc9224fa1d5f8d7ea9ee1'),
168:('usb-descriptors','fc30aa25a1c52ceb617af87c7eabe97befb83e7e'),
169:('apc-emulator','de5e96b377ed859e33008a7acfa70a7f894a70a0'),
170:('android','a3b9f7eb5b4cfd2a3985f8fc017ed29bc18a322f')}
checks=['Start','Play','Follow','Render','Recover','Exchange']

@dataclass(frozen=True)
class Row:
    key:str
    name:str
    number:int
    artifact:str
    environment:str
    log:str
    evidence:str
    resources:str
    test:str
    limit:str
    next:str
    guide:str
    @property
    def path(self):return f'R{self.number}'
    @property
    def owner(self):return pins[self.number][0]
    @property
    def revision(self):return pins[self.number][1]

rows=[Row('pi','Waveshare RP2040-PiZero',165,'Crossing-RP2040-PiZero.uf2',
'Native simulation + M0 model','pi','evidence.txt',
'181,804 B static SRAM · 32 KiB stack · 55,764 B gap · 120 MHz',
'UF2 rebuilt exactly. The linked Cortex-M0 concert matched 304,000 frames, saved both takes and reopened stopped. Overdub and undo matched the remaining 96,000 frames. Mock LCD, peer loss, bad card and torn boot selection passed.',
'The HAT needs an isolated interposer and excludes the peer. The peer excludes J2. SD imports are read-only. Flash write timing during a print remains unknown.',
'Use J1 with prepared samples. Check the interposer, silent startup, watchdog, and USB deadlines during a flash print.',
'Export first. Installing this standalone UF2 erases project slots, startup choice and tape. Keep BOOTSEL accessible.')]
for key,board,profile,resources in [
    ('weact','WeAct-RP2350B','r9_weact','451,524 B static · 48,188 B gap · 144 MHz · host D+ GP16 · UART TX GP32'),
    ('zero','RP2040-Zero','waveshare_rp2040_zero','216,620 B static · 20,948 B gap · 120 MHz · host D+ GP6 · UART TX GP0'),
    ('yd','YD-RP2040','yd163','216,620 B static · 20,948 B gap · 120 MHz · host D+ GP16 · UART TX GP0')]:
    cap='700 ms (33,600 frames)' if key=='weact' else '100 ms (4,800 frames)'
    ram='No fitted PSRAM assumed.' if key=='weact' else 'Internal memory only.'
    rows.append(Row(key,board.replace('-RP2350B',' RP2350B'),166,
    f'artifacts/{board}/{board}-Crossing-v1.uf2',
    'Native simulation + '+('M33' if key=='weact' else 'M0')+' subset','trio',f'results/{profile}.txt',
    resources,
    'The six native checks use expanded test storage. The exact linked image ran a 1,440-frame recording and undo in Unicorn. A different image booted with generation 4 played both full laps. Host loss preserved native PCM. SD failure and DIN fallback passed in simulation.',
    f'4 · The shipped RAM banks allow {cap} per take with its parent. A one-second pair needs 409,600 B. {ram} 6 · CDC exports work. Startup import needs a rebuilt image and sockets need rebinding.',
    'Use shorter prints or prepared takes. Verify durable writable media with a one-second pair, power-cycle recall and retry. Check port identity after replug.',
    'Use only the named standalone UF2. Confirm board and layout first. Recover through BOOTSEL or watchdog. Never use a standalone Zero image for Delta.'))
rows.extend([
Row('room','MIDI Room',167,'miniMIDI-R167.zip','Two Chromium clients · WebSocket','room','results/duet.txt',
'2 MiB live + 8 MiB replay per client · 600,000 B project · 20 ms blocks',
'Two independent browsers shared a real loopback session. The partner saw the patch, kept a separate view and saved the held step edit. Duplicate seat, stale input, lost sustain, reconnect and muted catch-up passed.',
'4, 6 · The reference engine records the pair. The shared UI plays prepared takes and has no general tape recorder, boot editor or arbitrary route editor. Journal limits constrain long joins.',
'Save locally before replacing a project. Use the private editor for files. Verify a live shared print, consent-based import and longer reconnects.',
'Extract the ZIP. Run node server.mjs in MIDI-Room, open the printed local URL and choose Play Crossing. Save before closing. Rejoin or start a fresh room.'),
Row('studio','miniMIDI Studio',168,'artifacts/miniMIDI-Studio.html','Chromium · WASM + simulated X1','studio','r168/results/browser.txt',
'4 MiB live + 8 MiB replay · three 204,800 B tape banks',
'The HTML rebuilt exactly. Browser, worker and fragmented serial simulation returned identical Hybrid edits. Live capture, unload, overdub and undo passed. Simulated R165 and R166 remote readback passed.',
'1–6 · Full connected controls need X1. The board consoles expose fewer commands. Physical Web Serial remains untested. Writable takes stop at one second. Legacy MMS is separate from MMP1.',
'Choose This browser or Simulate Pico. Use board remote for commands and download only. Verify a real serial endpoint and sustained playback.',
'Open the HTML in Chrome or Edge and choose Crossing. Save As before replacing a project. Clear startup selection or reload the factory project to recover.'),
])
for key,name,arch,cpu,memory in [
 ('v6','Linux Pi Zero','armhf','ARM1176 · VFPv2','86,496 B player · 13,478,104 B BSS'),
 ('v8','Linux Pi Zero 2 W','arm64','Cortex-A53','87,400 B player · 13,480,176 B BSS')]:
    rows.append(Row(key,name,169,f'crossing-{arch}.tar.gz',f'QEMU · {cpu}','linux',f'evidence/{arch}.txt',
    memory+' · 4 MiB project · 8 s RAM tape',
    'The packaged service matched the replay. Both CPU models exchanged and reopened edits. Fake USB inventory, headless socket, lost keys, HAT input, wrong ABI refusal and staged rollback passed.',
    '1–5 · GPIO and audio drivers were simulated. The HAT conflicts with PCM on BCM19–21. One playback endpoint, no hardware strip output or general MIDI Thru editor. Actual systemd and network recovery remain untested.',
    'Start headless. Use USB audio with the HAT. Verify physical enumeration, service restart, network rollback and real scheduling.',
    f'Use the {arch} package only on compatible userspace. Keep independent console access and the travel installation. Follow the staged install and removal guide.'))
rows.append(Row('android','Android native',170,'out/Crossing-arm64-v8a.apk','x86-64 AVD evidence + host JNI','jni','evidence/emulator.txt',
'87,400 B player · three 800-page banks · 61,497 KiB app PSS on emulator',
'Both signed APKs passed signature and alignment checks. Both rebuilt native libraries matched. Host JNI reproduced the supplied Android 9 emulator render. The earlier installed session exercised touch, MIDI, storage, sleep, background policy and boot recall.',
'1–6 · ARM64 execution is untested. The software audio HAL logged underruns after the comparison boundary. Physical USB power, sleep behavior, external exports and latency remain open.',
'Use the x86-64 APK for emulator work. Verify sustained ARM64 output, focus, sleep, held USB MIDI and provider export on an authorized phone.',
'Test-signed builds only. Export before replacing or removing. Recall a saved snapshot to recover. Save As and Use at boot are independent.'))
