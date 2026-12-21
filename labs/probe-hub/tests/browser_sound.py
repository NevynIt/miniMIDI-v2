"""Muted Chromium. Exercise the actual audio graph, with only static web assets."""
from pathlib import Path
import mimetypes
import re
import runpy
import sys
from urllib.parse import urlsplit
from urllib.request import build_opener, ProxyHandler

from playwright.sync_api import sync_playwright

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / 'tools'))
from serve import ASSETS, HEADERS  # noqa: E402

out = lab / 'build/previews'
out.mkdir(parents=True, exist_ok=True)
origin = 'https://probe.invalid'
labs, gallery = '/minimidi', '/example/miniMIDI-v2/'
live = sys.argv[1].rstrip('/') if len(sys.argv) > 1 else ''
files = {}
for path, item in ASSETS.items():
    if item.suffix not in ('.html', '.css', '.js', '.wasm', '.json'):
        continue
    files[path] = item.read_bytes()
    if live:
        with build_opener(ProxyHandler({})).open(live + path, timeout=5) as response:
            assert response.read() == files[path], path
if live:
    print('Live static assets match checkout', len(files))

# Same file names, renames and root adaptation as the Pages build.
link_home = runpy.run_path(str(lab.parents[1] / 'docs/showcase/navigation.py'))['link_home']
pages = {path: files[path] for path in ('/style.css', '/view.js', '/probe.wasm', '/probe.js')}
for source, name in (('simulator', 'index'), ('bench-map', 'wiring'), ('inspector', 'inspector')):
    text = files[f'/{source}.html'].decode()
    text = re.sub(r'<link .*https://fonts\..*\n', '', text)
    text = text.replace('href="./" style="color:inherit">Back to bench',
                        'href="../" style="color:inherit">All labs')
    pages[f'/{name}.html'] = link_home(Path('probe-hub') / f'{name}.html', text).encode()
pages['/'] = pages['/index.html']

# Observe genuine source.start, stop and master gain. No audio leaves Chromium.
watch = """
window.audit={contexts:[],notes:[],stops:0,detached:0};
const ac=window.AudioContext;
window.AudioContext=class extends ac {
  constructor(...args){super(...args);audit.contexts.push(this)}
  createGain(){
    const node=super.createGain(), drop=node.disconnect.bind(node);
    node.disconnect=(...args)=>{audit.detached++;return drop(...args)};
    audit.bus=node;
    return node;
  }
  createBufferSource(){
    const node=super.createBufferSource(), start=node.start.bind(node), stop=node.stop.bind(node);
    node.start=(...args)=>{
      const x=node.buffer.getChannelData(0);
      let h=0, peak=0;
      for(let v of x){h=(Math.imul(h,31)+Math.round(v*32768))|0;peak=Math.max(peak,Math.abs(v))}
      audit.notes.push({hash:h,peak,rate:node.buffer.sampleRate,n:x.length});
      audit.last=x;
      return start(...args);
    };
    node.stop=(...args)=>{audit.stops++;return stop(...args)};
    return node;
  }
};
"""
routes = [
    ('bench', '', '#boards article', '#strip button:nth-child(4)'),
    ('results', 'index.html#results', '#peaks strong', '#depth'),
    ('timing', '#r38', '#r38Wave circle', '[data-run=guard]'),
    ('three', 'simulator.html', '#slots .slot', '.slot button'),
    ('four', 'simulator.html?four', '#ports .port', '#long'),
    ('inspector', 'inspector.html', '#events button', '[data-scene=attack]'),
    ('wiring', 'bench-map.html', '#layout', '[data-circuit=slotC]'),
]


def check(browser, demo, public):
    name, path, ready, action = demo
    base = (gallery if public else labs + '/') + 'probe-hub'
    assets = pages if public else files
    home = origin + (gallery if public else labs)
    if public:
        path = path.replace('simulator.html', 'index.html').replace('bench-map.html', 'wiring.html')
    url = origin + base + '/' + path
    page = browser.new_page(viewport=dict(width=1300, height=920), service_workers='block')
    page.set_default_timeout(3900)
    failures = []
    page.on('pageerror', lambda e: failures.append(str(e)))
    page.on('websocket', lambda s: failures.append(s.url))
    page.add_init_script(watch)

    def serve(route):
        address = route.request.url
        if address == home:
            return route.fulfill(content_type='text/html', body='Menu')
        if address.startswith('https://fonts.'):
            return route.fulfill(content_type='text/css', body='')
        if not address.startswith(origin + base + '/'):
            failures.append(address)
            return route.abort()
        key = urlsplit(address).path[len(base):]
        if not public and key == '/observations.json':
            return route.fulfill(json={'rows': [], 'now': 0, 'probe': False, 'camera': False})
        if key not in assets:
            failures.append(key)
            return route.abort()
        return route.fulfill(headers={} if public else HEADERS, body=assets[key],
                             content_type=mimetypes.guess_type(key)[0] or 'text/html')

    page.route('**/*', serve)
    page.goto(url)
    loc, js = page.locator, page.evaluate
    loc(ready).first.wait_for()
    button = page.get_by_role('button', name='Enable sound', exact=True)
    brand = page.get_by_role('link', name='miniMIDI Labs index', exact=True)
    assert loc('header .sound-toggle').count() == 1
    assert button.is_visible() and button.get_attribute('aria-pressed') == 'false'
    assert brand.count() == 1 and 'miniMIDI' in brand.inner_text() and brand.locator('svg').count()==1
    assert brand.evaluate('(a)=>a.href') == home
    assert js('audit.contexts.length===0')
    page.keyboard.press('Tab')
    assert brand.evaluate('(a)=>a.matches(":focus-visible")'), name
    button.press('Enter')
    mute = page.get_by_role('button', name='Mute sound', exact=True)
    assert mute.get_attribute('aria-pressed') == 'true'
    page.wait_for_function('audit.contexts[0].state==="running" && audit.contexts[0].currentTime>0')
    assert js('audit.notes.length') == 1
    if name == 'results':
        loc(action).fill('16')
    else:
        loc(action).first.click()
    assert js('audit.notes[0].hash!==audit.notes.at(-1).hash'), (name, js('audit.notes'))
    if name == 'inspector':
        inspect(page)
    if name == 'bench':
        loc('[aria-controls=panelC]').click()
        loc('#pad12').click()
        assert 'Browser preview' in loc('#selection').inner_text() and not loc('dialog').is_visible()
        loc('[aria-controls=panelB]').click()
        loc('#tag').fill('MIDI')
        loc('#sendtag button').click()
        loc('[data-op=frame]').click()
        loc('[data-op=grid]').click()
        loc('#light').click()
        loc('#tour').click()
        assert 'Browser preview only' in loc('#log').inner_text()
        assert not loc('dialog').is_visible()
        assert js('audit.notes.at(-1).n>48000 && new Set(audit.notes.slice(-5).map(x=>x.hash)).size===5')
    if name == 'wiring':
        loc('#next').click()
        loc('#lookup').fill('zzzz')
        assert loc('#empty').is_visible()
        loc('[data-circuit=tdm]').click()
    if name == 'four':
        loc('#short').click()
        assert js('audit.notes.at(-1).hash!==audit.notes.at(-2).hash')
    if name == 'timing':
        for mode in ['base','pulse','guard','starve','late','lockout','halt','missed']:
            loc('[data-run='+mode+']').click()
        assert js('new Set(audit.notes.map(x=>x.hash)).size>=4')
    assert js('audit.notes.every(x=>x.rate===48000&&x.peak>0&&x.peak<4&&x.n<=144000)')
    assert not loc('.sound-issue').inner_text()
    before = js('audit.stops')
    mute.press('Space')
    assert button.get_attribute('aria-pressed') == 'false'
    assert js('audit.stops>='+str(before+1)+' && audit.bus.gain.value===0 && audit.detached===1')
    page.wait_for_function('audit.contexts[0].state==="closed"')
    total = js('audit.notes.length')
    if name=='results':
        loc(action).press('End')
    else:
        loc(action).first.click()
    assert js('audit.notes.length') == total
    if name=='bench':
        assert loc('#tag').input_value() == 'MIDI'
    button.click()
    assert js('audit.contexts.length===2 && audit.notes.length>'+str(total))
    js('window.dispatchEvent(new PageTransitionEvent("pagehide"))')
    assert button.is_visible() and js('audit.bus.gain.value===0')
    for w in [1300, 1080, 940, 855, 768, 640, 425, 390, 350, 320]:
        page.set_viewport_size(dict(width=w, height=920))
        assert js('document.documentElement.scrollWidth <= innerWidth'), (name,w)
        assert button.bounding_box()['x'] + button.bounding_box()['width'] <= w, (name,w)
        if w in (1300,390) and not public:
            page.evaluate('window.scrollTo(0,0)')
            page.wait_for_timeout(90)
            page.screenshot(path=out / f'{name}-{w}.png')
    brand.locator('svg').click()
    page.wait_for_url(home)
    page.goto(url)
    loc(ready).first.wait_for()
    assert js('audit.contexts.length===0')
    brand.press('Enter')
    page.wait_for_url(home)
    assert not failures, (name, failures)
    page.close()
    print('Gallery' if public else 'Labs', name, 'OK')


def inspect(page):
    js, loc = page.evaluate, page.locator
    # Ignore the 2 ms fade. Compare every remaining displayed sample, both passes.
    for name in ['attack','echo','tie','burst','chord']:
        loc('[data-scene='+name+']').click()
        assert js('''data.p.every((p,i)=>i<96||(audit.last[i]===p.dry/32768
                    &&audit.last[16384+2880+i]===p.wet/32768))'''), name
    for side in ['dry','wet','diff']:
        loc('[data-view='+side+']').click()
        assert js("""data.p.every((p,i)=>i<96 || audit.last[i] ===
            (mode==='diff'?(p.wet-p.dry)/2:p[mode])/32768)""")
    n=js('audit.notes.length')
    loc('[data-scene=silence]').click()
    assert js('audit.notes.length')==n
    loc('[data-scene=chord]').click()


with sync_playwright() as pw:
    with pw.chromium.launch(headless=True, args=[
        '--mute-audio', '--disable-audio-output', '--disable-background-networking',
        '--autoplay-policy=user-gesture-required'
    ]) as browser:
        for record in routes:
            check(browser, record, False)
        for record in routes[3:]:
            check(browser, record, True)
