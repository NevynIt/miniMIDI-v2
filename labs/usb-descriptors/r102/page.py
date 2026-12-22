"""Live static checks in muted Chromium with all board routes blocked."""
from pathlib import Path
import math,sys,json
from playwright.sync_api import sync_playwright
base=Path(__file__).resolve().parents[1]
folder=base/'build/r102'
url=sys.argv[1].rstrip('/')+'/'
ref=[json.loads(line) for line in (folder/'native.txt').read_text().splitlines()]
errors=[]
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--mute-audio','--disable-background-networking'])
    page=browser.new_page()
    page.set_default_timeout(6000)
    page.on('pageerror',lambda e: errors.append(str(e)))
    def static(route):
        req=route.request
        if req.method=='GET' and req.url.startswith(url) and '/api' not in req.url:
            return route.continue_()
        errors.append(req.url)
        return route.abort()
    page.route('**/*',static)
    page.add_init_script('window.AudioContext=class{ constructor() {throw Error("unexpected audio context");} };')
    page.goto(url+'#hub',wait_until='networkidle')
    get=page.locator
    assert get('.brand').get_attribute('href')=='/minimidi'
    assert get('#hub-view').is_visible() and not get('#connect').is_visible()
    assert not get('#error').is_visible(), (get('#error').inner_text(),errors)
    assert get('#r102-play').is_enabled(),errors
    got=page.evaluate("""async () => {
      const m=await UsbModel(), ask=m.cwrap('r102Trace','string',['number','number']);
      return [0,1].flatMap(busy=>[0,1,2].map(j=>JSON.parse(ask(busy,j))));
    }""")
    assert got==ref
    page.evaluate('() => {window.clips=[]; mmSound.score=rows=>clips.push(rows);}')
    for width in (1366,780,390,320):
        page.set_viewport_size({'width':width,'height':940})
        for i,data in enumerate(ref):
            get('#r102-mode').select_option(str(i//3))
            get('#r102-take').select_option(index=i%3)
            assert get('#r102-bars i').count()==24
            assert get('#r102-pad .on').count()==1
            assert get('#r102-out').inner_text()==f"{data['rt95']/1000:.3f} ms"
            assert get('#r102-irq').inner_text()==('5.10%' if i>=3 else '2.84%')
            assert get('#r102-peak').inner_text()==('81 µs' if i>=3 else '62 µs')
            assert get('#r102-lights').inner_text()==f"{data['lights']:,}"
            get('#r102-seek').press('End')
            assert get('#r102-position').inner_text()=='192 / 192'
            assert get('#r102-bar').inner_text()=='Bar 8 of 8'
            get('#r102-seek').press('Home')
            get('#r102-bars i').nth(8).click()
            assert get('#r102-state').inner_text()=='3 held · sustain'
            get('#r102-seek').press('ArrowRight')
            assert get('#r102-action').inner_text()=='K8 · 76'
            assert page.evaluate('document.documentElement.scrollWidth')<=width
        get('#r102-bars i').nth(5).click()
        get('.r102').screenshot(path=folder/f'view-{width}.png')
        get('#r102-play').press('Enter')
        page.wait_for_function("document.querySelector('#r102-seek').value>6")
        get('#r102-play').press('Enter')
        assert get('#r102-play').inner_text()=='Replay 8 bars'
        assert page.evaluate("clips.length")==0
    page.get_by_role('button',name='Enable sound').click()
    get('#r102-play').press('Enter')
    clip=page.evaluate('clips.at(-1)')
    assert len(clip)==8*14
    first_d4=next(row for row in clip if row[0]==62)
    assert math.isclose(first_d4[2],(ref[-1]['events'][12][0]-ref[-1]['events'][3][0])/1e6)
    assert len([r for r in clip if r[0]==35])==32
    assert [round(r[3]/.0011) for r in clip if r[0]==35][:4]==[32,64,96,127]
    page.get_by_role('button',name='Mute sound').click()
    get('#r96-pull').press('Enter')
    assert get('#r102-play').inner_text()=='Replay 8 bars'
    assert not errors,errors
    browser.close()
    print('R102 live · 6 traces, 1152 rows match native and WASM. Muted replay, opt-in score, navigation and slider at 1366/780/390/320 px. No board calls or audio context.')
