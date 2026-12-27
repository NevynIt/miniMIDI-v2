from playwright.sync_api import sync_playwright
from pathlib import Path
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--no-sandbox','--mute-audio','--disable-audio-output'])
    page=browser.new_page(offline=True)
    page.set_default_timeout(3000)
    errors=[]
    page.on('pageerror',lambda e:errors.append(str(e)))
    page.add_init_script("""window.AudioContext=class extends AudioContext{constructor(o){super({...o,sinkId:{type:'none'}})}}""")
    page.goto(Path('dist/circuit.html').resolve().as_uri())
    assert not errors,errors
    assert page.get_attribute('.brand','href')=='/minimidi'
    page.click('#play')
    assert page.evaluate('playing&&!node')
    page.click('#sound')
    assert page.evaluate('node&&pcm.some(x=>x!==0)')
    page.click('#sound')
    assert page.evaluate('!node&&LabSound.output.gain.value===0')
    page.click('#stop')
    page.get_by_label('Last',exact=True).fill('32')
    page.keyboard.press('Tab')
    page.click('#play')
    page.evaluate('start=performance.now()-2150')
    page.wait_for_function('page===16')
    page.evaluate('start=performance.now()-4050')
    page.wait_for_function('page===0')
    page.click('#stop')
    page.click('#rhythm')
    page.select_option('#mode','9')
    page.click('#play')
    assert page.evaluate('playing&&plans[0].frames===192000')
    page.click('#stop')
    page.fill('#chain','2 1')
    page.keyboard.press('Tab')
    assert page.evaluate('order(0).join(",")==="1,0"')
    page.click('#undo')
    assert page.evaluate('order(0).join(",")==="0,1"')
    import tempfile,zipfile
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)/'test.ncs'
        with zipfile.ZipFile('/tmp/minimidi-circuit/Tracks.zip') as z:
            path.write_bytes(z.read(next(n for n in z.namelist() if n.endswith('.ncs') and not n.startswith('__'))))
        for selector,file in [('#file',path),('#folder',d)]:
            page.click('#rhythm')
            page.set_input_files(selector,file)
            page.wait_for_function("document.querySelector('#info').textContent.includes('test.ncs')")
        path.write_bytes(b'bad')
        page.set_input_files('#file',path)
        page.wait_for_function("document.querySelector('#info').textContent.includes('Previous project retained')")
    print('Follow through wrap, scene edit, undo, standalone, folder and invalid session OK')
    for name in ['Tracks','Rhythm']:
        page.set_input_files('#file','/tmp/minimidi-circuit/'+name+'.zip')
        page.wait_for_function("document.querySelector('#info').textContent.includes('.ncs') && document.querySelector('#info').textContent.startsWith('"+name+"')")
        print(page.text_content('#info'),page.locator('#files option').count())
        page.click('#play')
        assert page.evaluate('playing'),page.text_content('#report')
        page.click('#stop')
        page.click('#toggle')
        page.click('#undo')
    for width in [320,390,800,1280]:
        page.set_viewport_size(dict(width=width,height=820))
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'),width
    assert not errors,errors
    browser.close()
    print('Muted playback, mute, stop, scene, local ZIPs, undo, widths OK')
