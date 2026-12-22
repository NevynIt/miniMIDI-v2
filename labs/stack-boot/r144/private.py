"""Private, muted Playwright controller. No HTTP listener or device discovery.
Default transport is a local executable. Only R123 may attach to an armed A.
"""
from pathlib import Path
from contextlib import contextmanager
import argparse, os, re, select, subprocess, time
from playwright.sync_api import sync_playwright
from browser import drive

HERE = Path(__file__).resolve().parent
STOP = '/tmp/minimidi-watch-20261219/STOP'
ROUNDS = '/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py'
ALLOWED = r'state|panic|mix|dry|solo [0-4]|cut [0248]|edit [0-9]{1,10} [0-9]{1,10} (?:[02468]|1[024]) [01]'


def check(ok, text):
    if not ok:
        raise RuntimeError(text)


def guard():
    check(not os.path.lexists(STOP), 'STOP')


@contextmanager
def endpoint(claim):
    guard()
    if not claim:
        proc = subprocess.Popen([HERE/'build/alpha-sim'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        try:
            def model(line):
                proc.stdin.write((line+'\n').encode())
                proc.stdin.flush()
                check(select.select([proc.stdout],[],[],1)[0], 'Simulation timeout')
                return proc.stdout.readline().decode().strip()
            yield model
        finally:
            proc.stdin.close()
            proc.wait(timeout=2)
        return
    import serial
    def allowed():
        status = subprocess.check_output(['python3',ROUNDS,'status'],text=True).splitlines()
        check(f'Active R123 by stack-boot ({claim})' in status,'R123 claim required')
    allowed()
    root = Path('/sys/bus/usb/devices/5-1')
    uid = os.environ['ALPHA_UID']
    check(re.fullmatch('[A-F0-9]{16}',uid) and (root/'serial').read_text().strip()==uid,'Alpha identity')
    node, = root.parent.glob('5-1:1.0/tty/ttyACM*')
    port = Path('/dev/lab-serial')/node.name
    check(port.stat().st_rdev==os.makedev(*map(int,(node/'dev').read_text().split(':'))),'Hotplug')
    guard()
    with serial.Serial(str(port),115200,timeout=.4,write_timeout=.4,exclusive=True) as dev:
        def send(s):
            guard()
            dev.write((s+'\n').encode())
            line=dev.readline()
            check(line.endswith(b'\n'),'No complete Alpha reply')
            return line.decode('ascii').strip()
        check(re.fullmatch(r'R144 A gen=[1-9]\d* run=[1-9]\d* running=1 oe=[0-9a-f]+',send('panel')),
              'Expected already armed R144 Alpha')
        yield send


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--r123',help='Separate active claim. Omit for local simulation.')
    parser.add_argument('--window',action='store_true',help='Manual controls for up to 90 seconds')
    args=parser.parse_args()
    with endpoint(args.r123) as send, sync_playwright() as pw:
        def checked(line):
            guard()
            check(re.fullmatch(ALLOWED,line),'Invalid command')
            result=send(line)
            print(line,result,flush=True)
            return result
        browser=pw.chromium.launch(headless=not args.window,args=['--mute-audio','--no-sandbox'])
        page=browser.new_page()
        page.expose_function('alphaCommand',checked)
        files={'r144.html':HERE/'r144.html','r144.js':HERE/'r144.js','style.css':HERE.parent/'r28/web/style.css'}
        def local(route):
            name=route.request.url.split('/')[-1]
            if name in files:
                route.fulfill(path=files[name])
            else:
                route.abort()
        page.route('**/*',local)
        page.goto('http://quartet.invalid/r144.html')
        if args.window:
            deadline=time.monotonic()+90
            while not page.is_closed() and time.monotonic()<deadline:
                guard()
                page.wait_for_timeout(100)
        else:
            drive(page)
            # Drain the final read before closing the Playwright binding.
            page.evaluate("clearInterval(loop)")
            page.wait_for_function("() => !inFlight")
            before=checked('state').split()
            check(before[0]=='Q' and int(before[2])==4,'Browser edit not committed')
            page.close()
            time.sleep(.45)
            after=checked('state').split()
            check(after[0]=='Q' and int(after[1])>int(before[1])+250 and before[-2]!=after[-2],
                  'Transport stalled after browser close')
            print('Continued after close',int(after[1])-int(before[1]),'blocks')
        browser.close()


if __name__=='__main__':
    main()
