"""Live GETs only, no browser device APIs, Web Audio into a null sink."""
import csv,sys
from pathlib import Path
from playwright.sync_api import sync_playwright
base=Path(__file__).resolve().parents[1]
url=sys.argv[1].rstrip('/')+'/'
cases={(r['stack'],r['take']):r for r in csv.DictReader((base/'r112/results/runs.csv').open())}
views=[('on','duplexMidi'),('off','mixed'),('on','mixed'),('on','full32')]
errors=[]
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--mute-audio','--disable-audio-output','--no-proxy-server','--disable-background-networking'])
    p=browser.new_page()
    p.set_default_timeout(6500)
    p.on('pageerror',lambda e:errors.append(str(e)))
    def local(route):
        req=route.request
        if req.url==url+'minimidi':return route.fulfill(status=200,body='menu')
        if req.method=='GET' and req.url.startswith(url) and '/api' not in req.url:
            return route.continue_()
        errors.append(req.url)
        return route.abort()
    p.route('**/*',local)
    p.add_init_script('''for(const k of ['usb','serial','mediaDevices','requestMIDIAccess'])
        Object.defineProperty(navigator,k,{value:undefined});
        window.taps=[];
        window.AudioContext=class extends AudioContext {
          constructor(opts){super({...opts,sinkId:{type:'none'}});}
        };
        const connect=AudioNode.prototype.connect;
        AudioNode.prototype.connect=function(node,...args){
          if(node===this.context.destination){
            if(this.context.sinkId?.type!=='none') throw Error('Not a null sink');
            const a=this.context.createAnalyser();
            connect.call(this,a);
            taps.push(a);
          }
          return connect.call(this,node,...args);
        };
        window.peak=()=>Math.max(0,...taps.map(t=>{
          const buffer=new Float32Array(t.fftSize);t.getFloatTimeDomainData(buffer);
          return Math.max(...buffer.map(Math.abs));
        }))''')
    p.goto(url+'#hub',wait_until='networkidle')
    g=p.locator
    assert g('#r112-play').is_enabled() and not g('#error').is_visible(),errors
    for width in (1366,800,390,320):
        p.set_viewport_size({'width':width,'height':1000})
        for i,k in enumerate(views):
            g('#r112-mode').select_option(index=i)
            x=cases[k]
            for key,expected in [('usb',x['framePct']+'%'),('dsp',x['renderPct']+'%'),
                ('peak',x['core0_max']+' / 1,000 µs'),('note',f"{int(x['note95'])/1000:.3f} ms"),
                ('lamps',f"{int(x['lamps']):,}"),('bytes',f"{int(x['rd_bytes'] or 0)//1024:,} KiB")]:
                assert g('#r112-'+key).inner_text()==expected,(k,key,expected,g('#r112-'+key).inner_text())
            assert p.evaluate('document.documentElement.scrollWidth')<=width,width
        g('#r112-mode').select_option(index=2)
        g('#r112-solo').press('Enter')
        assert 'Delta' in g('#r112-bar').inner_text() and g('#r112-wave i').count()==64
        assert p.evaluate('taps.length')==0
        g('.r112').screenshot(path=base/f'build/r112/hub-{width}.png')
        g('#r112-play').press('Enter')
    p.set_viewport_size({'width':1200,'height':900})
    p.get_by_role('button',name='Enable sound').click()
    assert p.evaluate('taps.length')==0
    g('#r112-solo').press('Enter')
    p.wait_for_timeout(300)
    print('Preview',p.evaluate('({secure:isSecureContext, state:taps.map(t=>t.context.state),level:peak(),error:document.querySelector(".mm-sound-error")?.textContent})'),errors,flush=True)
    p.wait_for_function('peak()>.002')
    p.get_by_role('button',name='Mute sound').click()
    p.wait_for_timeout(160)
    assert p.evaluate('peak()')==0
    g('#r102-play').press('Enter')
    assert g('#r112-play').inner_text()=='Replay 8 bars'
    g('#r112-play').press('Enter')
    assert g('#r102-play').inner_text()=='Replay 8 bars'
    g('button[data-page=designer]').click()
    assert g('#r112-play').text_content()=='Replay 8 bars'
    g('.brand').press('Enter')
    assert p.url==url+'minimidi'
    assert not errors,errors
    browser.close()
    print('R112 · live CSV parity, 4 layouts, silent default, cue, null-sink opt-in, mute, replay and keyboard menu. No device requests.')
