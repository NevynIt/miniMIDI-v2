"""Muted Chromium. Exercise the final gain on every built standalone page."""
from pathlib import Path
import runpy
from urllib.parse import urlparse
from playwright.sync_api import sync_playwright

dist = Path('dist')
out = Path('build/sound')
out.mkdir(exist_ok=True, parents=True)
home = 'https://lab.invalid'
lab = '/minimidi/sequencer/'
gallery = '/gallery/'
link_home = runpy.run_path('../../docs/showcase/navigation.py')['link_home']
actions = {
    'index.html': '#play', 'miniMIDI-sequencer.html': '#play',
    'night-train.html': '#connect', 'night8.html': '#play',
    'jump.html': '#exact', 'Glasshouse.html': '#hearStraight',
    'Afterimage.html': '#hearTake', 'Afterimage-AB.html': '#play',
    'r83.html': '#preview', 'memory.html': '#play',
}
if (dist / 'rehearsal.html').is_file():
    actions['rehearsal.html'] = '#play'
if (dist / 'circuit.html').is_file():
    actions['circuit.html'] = '#play'
if (dist / 'tape.html').is_file():
    actions['tape.html'] = '#play'
if (dist / 'after-you.html').is_file():
    actions['after-you.html'] = '#play'
assert set(actions) == {p.name for p in dist.glob('*.html')}


def local(route):
    # All HTTP is intercepted, including the two simulated index destinations.
    path = urlparse(route.request.url).path
    if path in ('/minimidi', gallery):
        return route.fulfill(content_type='text/html', body='<title>Experiment menu</title>')
    if path.startswith(lab):
        return route.fulfill(path=dist / path[len(lab):])
    if path.startswith(gallery):
        relative = Path(path[len(gallery):])
        src = dist / relative.name
        if src.suffix == '.html':
            return route.fulfill(content_type='text/html', body=link_home(relative, src.read_text()))
        return route.fulfill(path=dist / path.split('sequencer/')[1])
    return route.abort()


meter = """
for (const k of ['mediaDevices','requestMIDIAccess','serial','usb'])
  Object.defineProperty(navigator,k,{value:undefined});
window.AudioContext=class Silent extends AudioContext {
  constructor(opts) { super({...opts, sinkId:{type:'none'}}); }
};
window.taps=[];
const start=AudioBufferSourceNode.prototype.start;
AudioBufferSourceNode.prototype.start=function(...args){
  if (this.context instanceof AudioContext) window.lastBuffer=this.buffer;
  return start.apply(this,args);
};
window.maximum=(lo,hi,ch=0)=>{
  let peak=0;
  for(const sample of lastBuffer.getChannelData(ch).subarray(lo,hi))
    peak=Math.max(peak,Math.abs(sample));
  return peak;
};
const connect=AudioNode.prototype.connect;
AudioNode.prototype.connect=function(dest,...args){
  if (dest instanceof AudioDestinationNode && this.context instanceof AudioContext) {
    const analyser=this.context.createAnalyser();
    analyser.fftSize=1024;
    taps.push({gain:this,analyser});
    connect.call(this,analyser);
    connect.call(analyser,dest);
    return dest;
  }
  return connect.call(this,dest,...args);
};
window.peak=()=>taps.reduce((peak,{analyser})=>{
  const data=new Float32Array(analyser.fftSize);
  analyser.getFloatTimeDomainData(data);
  return Math.max(peak,...data.map(Math.abs));
},0);
"""


def check_button(page, on):
    label = 'Mute sound' if on else 'Enable sound'
    button = page.get_by_role('button', name=label, exact=True, pressed=on)
    assert button.is_visible() and button.inner_text() == label
    assert page.locator('header #sound').count() == 1
    assert page.locator('#sound-error').is_hidden()


def check_link(page):
    link = page.get_by_role('link', name='miniMIDI Labs index', exact=True)
    assert link.count() == 1 and link.locator('svg').is_visible()
    assert 'miniMIDI' in link.text_content()
    assert link.evaluate('a=>a.tabIndex===0 && a===document.querySelector("header a")')
    return link


def silent(page):
    page.wait_for_timeout(95)
    assert page.evaluate('peak()===0')


def audible(page):
    # Several pages disallow eval, so poll directly through the browser protocol.
    for _ in range(160):
        value = page.evaluate('peak()')
        if value > .0002:
            break
        page.wait_for_timeout(25)
    else:
        raise AssertionError((page.url, page.inner_text('#sound-error'), page.evaluate(
            '[LabSound.enabled, taps.length, LabSound.context().state, LabSound.context().currentTime]')))
    assert page.evaluate('taps.length===1 && taps[0].gain===LabSound.output')
    return value


def preferences(browser):
    context = browser.new_context()
    context.set_default_timeout(5000)
    context.add_init_script(meter)
    context.route('**/*', local)
    errors = []
    context.on('page', lambda p: p.on('pageerror', lambda e: errors.append(str(e))))
    desk, demo, peer = (context.new_page() for _ in range(3))
    # The menu stands in for another lab sharing the same origin.
    peer.goto(home + '/minimidi')
    get = "localStorage.getItem('minimidi.sound')"
    desk.goto(home + lab + 'index.html')
    check_button(desk, False)
    assert peer.evaluate(get) is None
    peer.evaluate("localStorage.setItem('minimidi.sound','ON')")
    desk.reload()
    check_button(desk, False)
    assert peer.evaluate(get) == 'ON'
    desk.click('#sound')
    assert peer.evaluate(get) == 'on'
    for name, action in actions.items():
        demo.goto(home + lab + name)
        check_button(demo, True)
        assert demo.evaluate('!LabSound.listening && !taps.length')
        demo.click(action)
        audible(demo)
        # Another tab silences active transports and in-flight preview work.
        desk.click('#sound')
        demo.get_by_role('button', name='Enable sound', exact=True).wait_for()
        check_button(demo, False)
        assert peer.evaluate(get) == 'off'
        assert demo.evaluate('LabSound.output.gain.value===0')
        silent(demo)
        desk.click('#sound')
        demo.get_by_role('button', name='Mute sound', exact=True).wait_for()
        check_button(demo, True)
        silent(demo)  # a remote enable alone does not restart output
    demo.click('#sound')
    desk.get_by_role('button', name='Enable sound', exact=True).wait_for()
    check_button(desk, False)
    desk.reload()
    check_button(desk, False)
    assert peer.evaluate(get) == 'off'
    peer.evaluate("localStorage.setItem('minimidi.sound','on')")
    desk.get_by_role('button', name='Mute sound', exact=True).wait_for()
    desk.click('#play')
    audible(desk)
    desk.evaluate("dispatchEvent(new PageTransitionEvent('pagehide',{persisted:true}))")
    silent(desk)
    assert peer.evaluate(get) == 'on'
    for choice in ['off', 'on']:
        desk.evaluate("""choice=>{
          localStorage.setItem('minimidi.sound',choice);
          dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}));
        }""", choice)
        check_button(desk, choice == 'on')
        silent(desk)
    # An interaction unlocks an already running desk after a passive restore.
    desk.keyboard.down('a')
    audible(desk)
    desk.keyboard.up('a')
    peer.evaluate("localStorage.clear()")
    desk.get_by_role('button', name='Enable sound', exact=True).wait_for()
    silent(desk)
    assert peer.evaluate(get) is None
    context.close()
    assert not errors, errors
    print(f'PASS shared on/off, next play on all {len(actions)} pages, cross-tab mute, pageshow, invalid and cleared key')

    for deny in ["Object.defineProperty(window,'localStorage',{get(){throw Error('denied')}})",
                 "Storage.prototype.setItem=()=>{throw Error('full')}"]:
        page = browser.new_page()
        page.route('**/*', local)
        page.add_init_script(meter)
        page.add_init_script(deny)
        page.on('pageerror', lambda e: errors.append(str(e)))
        page.goto(home + lab + 'index.html')
        check_button(page, False)
        page.click('#sound')
        page.evaluate("dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))")
        check_button(page, True)
        page.click('#play')
        audible(page)
        page.click('#sound')
        check_button(page, False)
        silent(page)
        page.close()
        assert not errors, errors
    print('PASS storage denied or full, page-local opt-in and immediate mute')


with sync_playwright() as pw:
    browser = pw.chromium.launch(args=['--no-sandbox', '--mute-audio', '--disable-audio-output'])
    print('Chromium', browser.version, flush=True)
    for filename, action in actions.items():
        page = browser.new_page(viewport={'width': 1280, 'height': 850})
        page.route('**/*', local)
        page.add_init_script(meter)
        page.set_default_timeout(5000)
        errors = []
        page.on('pageerror', lambda e: errors.append(str(e)))
        page.goto(home + lab + filename)
        print(filename, end=' ', flush=True)
        assert not errors, errors
        check_button(page, False)
        check_link(page)
        assert page.evaluate('taps.length===0')
        assert page.locator('audio[autoplay],video[autoplay]').count() == 0
        if filename == 'index.html':
            page.click('details.night-links summary')
            links = page.locator('.night-links a').evaluate_all('aa=>aa.map(a=>a.getAttribute("href"))')
            expected = set(actions) - {'index.html','miniMIDI-sequencer.html'}
            if (dist / 'timed/index.html').is_file():
                expected.add('timed/index.html')
            if (dist / 'edit/index.html').is_file():
                expected.add('edit/index.html')
            if (dist / 'sram/index.html').is_file():
                expected.add('sram/index.html')
            if (dist / "keep/index.html").is_file():
                expected.add("keep/index.html")
            if (dist / 'player/index.html').is_file():
                expected.add('player/index.html')
            if (dist / 'transport/index.html').is_file():
                expected.add('transport/index.html')
            if (dist / 'clock/index.html').is_file():
                expected.add('clock/index.html')  # silent infrastructure trace
            assert set(links) == expected
            page.click('details.night-links summary')
        for w in [320, 390, 600, 790, 960, 1280]:
            page.set_viewport_size({'width': w, 'height': 850})
            assert page.evaluate('''() => {
              const b=document.querySelector('#sound').getBoundingClientRect();
              const a=document.querySelector('header a').getBoundingClientRect();
              return b.right<=innerWidth && b.width>=100 && a.left>=0 && a.right<b.left &&
                document.documentElement.scrollWidth<=innerWidth;
            }'''), (filename, w, page.evaluate('document.documentElement.scrollWidth'))
            assert page.evaluate('''() => {
              const header=document.querySelector('header').getBoundingClientRect();
              return [...document.querySelectorAll('header a')].filter(a=>a.offsetWidth&&!a.closest('details'))
                .every(a=>a.getBoundingClientRect().bottom<=header.bottom+1);
            }'''), (filename, 'link outside header', w)
            if w in [390, 1280]:
                page.locator('header').screenshot(path=out / f'{filename}-{w}.png')
        # Opt-in alone starts no song. Check both keyboard activation keys.
        page.locator('#sound').press('Space')
        check_button(page, True)
        silent(page)
        page.locator('#sound').press('Enter')
        check_button(page, False)
        # A user can engage transport while muted, and hear it only on opt-in.
        transport = not action.startswith(('#hear', '#preview'))
        if transport:
            page.click(action)
            silent(page)
        else:
            assert page.is_disabled(action)
        page.locator('#sound').press('Enter')
        check_button(page, True)
        if not transport:
            silent(page)
            page.click(action)
        peak = audible(page)
        page.locator('#sound').press('Space')
        check_button(page, False)
        assert page.evaluate('LabSound.output.gain.value===0')
        silent(page)
        if filename == 'index.html':
            # Select each of the other preset arrangements on a running desk.
            for song in ['2','3','5','4']:
                page.select_option('#song', song)
                page.wait_for_timeout(350)
                silent(page)
                page.click('#sound')
                audible(page)
                page.click('#sound')
            page.select_option('#song', '0')
            page.wait_for_timeout(900)
            page.click('#sound')
            page.keyboard.down('a')
            audible(page)
            page.keyboard.up('a')
        if filename == 'rehearsal.html':
            page.select_option('#pass', '1')  # isolate the rhythm section
            page.click('[data-f="384000"]')
            page.click('#sound')
            silent(page)
            assert page.evaluate('maximum(384000,576000)===0 && maximum(384000,576000,1)===0')
            page.click('[data-f="576000"]')
            audible(page)
            page.click('#sound')
        if filename == 'jump.html':
            for name in ('#straight', '#between'):
                page.click(name)
                page.click('#sound')
                audible(page)
                page.click('#sound')
        if filename == 'memory.html':
            page.click('#play')  # pause
            page.click('#later')
            page.click('#sound')
            page.click('#play')
            audible(page)
            assert page.evaluate('lastBuffer.length===take.length')
            page.click('#play')
            silent(page)
        if filename in ('Glasshouse.html', 'Afterimage.html'):
            assert page.evaluate('lastBuffer.length > 16*48000')
            # The attack at bar nine has travelled right on the full path.
            if filename=='Glasshouse.html':
                assert page.evaluate('maximum(864000,868800,1)>maximum(864000,868800,0)*2')
            page.click('#sound')
            page.click('#hearJump')
            audible(page)
            assert page.evaluate('lastBuffer.length < 4*48000')
            page.click('#hearJump')
            silent(page)
        if filename == 'r83.html':
            page.click('#sound')
            for key in page.locator('#case option').evaluate_all('os=>os.map(o=>o.value)'):
                page.select_option('#case', key)
                page.click('#preview')
                audible(page)
                if key=='band':
                    assert page.evaluate('maximum(0,11520)===0 && maximum(11520,12520)>.001')
                page.click('#sound')
                silent(page)
                page.click('#sound')
        if filename == 'night8.html':
            page.click('#reset')
            page.click('#sound')
            page.click('#first')
            page.click('#record')
            page.keyboard.down('a')
            page.wait_for_timeout(95)
            page.keyboard.up('a')
            page.click('#finish')
            page.click('#keep')
            page.click('#later')
            silent(page)
            page.click('#listenTake')
            audible(page)
        if page.evaluate('LabSound.enabled'):
            page.click('#sound')
        # Real keyboard and pointer navigation under both mount conventions.
        check_link(page).press('Enter')
        page.wait_for_url(home + '/minimidi')
        for folder in ('sequencer/', 'sub/demos/sequencer/'):
            page.goto(home + gallery + folder + filename)
            check_button(page, False)
            logo = check_link(page)
            if folder == 'sequencer/':
                logo.locator('svg').click()
            else:
                logo.press('Enter')
            page.wait_for_url(home + gallery)
        assert not errors, errors
        print(f'PASS peak {peak:.4f}, muted 0, home ×3', flush=True)
        page.close()
    preferences(browser)
    browser.close()
