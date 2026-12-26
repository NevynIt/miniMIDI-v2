"""Extracted app, digital loopback only. No real device enumeration."""
import os,sys,threading,tempfile,time,socket
from pathlib import Path
from playwright.sync_api import sync_playwright
guest=Path(os.environ.get("TEST_ROOT","build/verify/root")).resolve()
app=guest/'opt/minimidi-crossing15'
sys.path.insert(0,str(app))
import crossing as c, web
os.chdir(app)
kit=Path(os.environ.get('ZERO_WORK','/mnt/data/zero-work'))
os.environ['LD_LIBRARY_PATH']=str(kit/'cross/usr/lib/x86_64-linux-gnu')
argv=[kit/'cross/usr/bin/qemu-arm','-cpu','arm1176','-L',guest,'./crossing']
class Capture:
    signal=False
    def __init__(self,*args):pass
    def write(self,data):
        if any(data): Capture.signal=True
        time.sleep(.005)
    def close(self):pass

def make():
    return c.Session(c.Engine(argv),folder,None,lambda:{'USB':[('main','null','abcd:0001')]},pcm=Capture)

with tempfile.TemporaryDirectory() as tmp:
    folder=Path(tmp)
    card=folder/'card0'
    card.mkdir()
    (card/'usbid').write_text(c.APC)
    (card/'midi0').write_text('Input 0\nOutput 0\n')
    assert list(c.inventory(folder,folder,folder/'absent').values())[-1][0][1]==('hw:0,0,0','hw:0,0,1')
    s=make()
    assert s.state()[10]==12
    assert s.incoming(102,144,60,101)=='ok' and s.cycle() and Capture.signal
    s.incoming(102,128,60,0)
    s.command('mute')
    s.incoming(102,144,64,100)
    assert not s.cycle()
    s.incoming(102,128,64,0)
    s.close()
    print('Single mk2 entry mapped to both jacks. Pages, key-first audio and explicit mute before browser.')
    Capture.signal=False
    s=make()
    assert not s.cycle()
    path=str(folder/'control')
    running=threading.Event()
    running.set()
    owner=threading.Thread(target=c.control,args=(s,path,running.is_set))
    owner.start()
    original=socket.socket.connect
    def redirect(sock,target):
        return original(sock,path if target==c.SOCKET else target)
    socket.socket.connect=redirect
    server=web.Server(('127.0.0.1',0),web.Player)
    worker=threading.Thread(target=server.serve_forever)
    worker.start()
    try:
        with sync_playwright() as pw:
            browser=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
            page=browser.new_page()
            page.set_default_timeout(4000)
            page.on("pageerror",lambda e: print(e))
            page.on("response", lambda r: print(r.url,r.status))
            url='http://127.0.0.1:'+str(server.server_address[1])
            page.goto(url)
            assert page.locator('section button').count()==13
            assert not Capture.signal
            page.get_by_text('Enable sound',exact=True).click()
            page.wait_for_function("document.querySelector('output').textContent==='Enable sound'")
            page.get_by_text('C4',exact=True).click()
            page.wait_for_function("document.querySelector('output').textContent==='C4'")
            assert Capture.signal
            page.get_by_text('Mute sound').click()
            page.wait_for_function("document.querySelector('output').textContent==='Mute sound'")
            assert s.output is None
            page.locator('#phone').check()
            with page.expect_response('**/72.wav') as response:
                page.get_by_text('C5',exact=True).click()
            assert response.value.body()[:4]==b'RIFF'
            assert page.request.post(url+'/save',headers={'X-Music':'1'}).status==403
            assert page.request.post(url+'/enable').status==403
            browser.close()
        print('Muted Chromium HTTP → local socket → QEMU: thirteen buttons, C4 PCM, mute, C5 WAV, non-musical request refused')
    finally:
        server.shutdown()
        server.server_close()
        running.clear()
        worker.join()
        owner.join()
