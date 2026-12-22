"""Exercise the stand-alone deck without devices or an audio destination."""
from pathlib import Path
from playwright.sync_api import sync_playwright

out = Path('build/r141').resolve()
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=['--no-sandbox','--mute-audio','--disable-audio-output'])
    page = browser.new_page(viewport={'width':1140,'height':865}, offline=True)
    page.set_default_timeout(5000)
    page.add_init_script("""
        for(const k of ['mediaDevices','requestMIDIAccess','serial','usb'])
          Object.defineProperty(navigator,k,{value:undefined});
        window.AudioContext = class Silent extends AudioContext {
          constructor(opts){ super({...opts,sinkId:{type:'none'}}); }
        };
        window.plays=[];
        const start=AudioBufferSourceNode.prototype.start;
        AudioBufferSourceNode.prototype.start=function(...args){
          plays.push(this);
          return start.apply(this,args);
        };
        window.matchTape=()=>{
          const b=plays.at(-1).buffer, expected=solo<0?tape:layers[solo].dry;
          if(b.length!==192000 || b.sampleRate!==48000 || b.numberOfChannels!==2)return false;
          for(let c=0;c<2;c++){
            const data=b.getChannelData(c);
            if(!data.every((x,i)=>x*32768===expected[i*2+c]))return false;
          }
          return true;
        };
    """)
    errors=[]
    page.on('pageerror',lambda e: errors.append(str(e)))
    page.on('console',lambda msg: errors.append(msg.text) if msg.type=='error' else None)
    page.goto((out/'Tape-relay.html').as_uri())
    page.wait_for_selector('#play')
    assert page.get_attribute('.brand','href')=='/minimidi'
    assert page.evaluate('plays.length===0')
    page.screenshot(path=out/'start.png')
    def crc(s):
        assert s in page.text_content('#report'), page.text_content('#report')
    def add(n):
        page.locator('.track button').nth(n-1).click()
        assert page.evaluate('matchTape()')
    crc('4c869cdf')
    page.click('#play')
    assert page.evaluate('plays.length===0')
    page.click('#sound')
    assert page.evaluate('matchTape() && plays.at(-1).loop')
    add(2)
    crc('03eae81d')
    page.select_option('#stall','1')
    add(3)
    crc('03eae81d')
    assert '1770 ms' in page.text_content('#status')
    add(3)
    crc('066690ef')
    assert '7/16' in page.text_content('#report')
    for n in (1,2,3):
        add(n)
        assert page.evaluate('solo')==n-1
        add(n)
        assert page.evaluate('solo===-1')
    page.click('#undo')
    crc('03eae81d')
    page.select_option('#feedback','5000')
    page.select_option('#stall','2')
    add(3)
    crc('3a831b74')
    page.click('#sound')
    assert page.evaluate('!node && LabSound.output.gain.value===0')
    page.click('#stop')
    assert page.evaluate('!rolling && !node')
    page.screenshot(path=out/'mixed.png')
    for w in [320,390,525,526,720,820,1280]:
        page.set_viewport_size({'width':w,'height':900})
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'), w
        if w==390:
            page.screenshot(path=out/'small.png', full_page=True)
    page.select_option('#boards','1')
    page.select_option('#feedback','10000')
    page.locator('.track button').nth(1).click()
    crc('4c869cdf')
    assert '770 ms' in page.text_content('#status')
    assert page.is_disabled('#undo')
    assert not errors, errors
    browser.close()
    print('PASS muted browser, exact loop, solos, undo, feedback, recovery, mute, stop, widths')
