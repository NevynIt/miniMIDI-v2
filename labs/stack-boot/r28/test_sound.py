"""Probe browser buffers without sending audio to the host."""
from playwright.sync_api import sync_playwright,expect

base='http://127.0.0.1:8102/'
with sync_playwright() as pw:
    browser=pw.chromium.launch(args=['--no-sandbox','--mute-audio'])
    for width in (360,1280):
        for path in ('','r40.html','r41.html','r44.html','r104.html','r126.html','r137.html'):
            page=browser.new_page(viewport={'width':width,'height':920})
            page.set_default_timeout(3000)
            errors=[]
            page.on('pageerror',lambda e: errors.append(e))
            page.add_init_script("""window.starts=0;
              const start=AudioBufferSourceNode.prototype.start;
              AudioBufferSourceNode.prototype.start=function(...args){
                window.node=this; starts++;
                return start.apply(this,args);
              };
              const stop=AudioBufferSourceNode.prototype.stop;
              AudioBufferSourceNode.prototype.stop=function(...args){
                this.stopped=true; return stop.apply(this,args);
              };""")
            page.goto(base+path,wait_until='networkidle')
            toggle=page.get_by_role('button',name='Enable sound')
            expect(toggle).to_have_attribute('aria-pressed','false')
            assert page.evaluate('starts===0 && [...document.querySelectorAll("[data-preview]")].every(b=>b.disabled)')
            page.press('#sound','Enter')
            expect(page.locator('#sound')).to_have_text('Mute sound')
            assert page.evaluate('starts===0')
            def play(kind):
                count=page.evaluate('starts')
                page.click(f'[data-preview="{kind}"]')
                page.wait_for_function('starts==='+str(count+1))
                return page.evaluate("""() => {
                  const buf=node.buffer, arr=buf.getChannelData(0);
                  let max=0,zeros=0;
                  arr.forEach((v,i)=>{max=Math.max(max,Math.abs(v));if(i&&v>=0&&arr[i-1]<0) zeros++});
                  if(!(max>.01 && max<.151) || !zeros) throw Error('invalid samples');
                  return [buf.numberOfChannels,buf.length,zeros]
                }""")
            if path=='r137.html':
                import hashlib, struct
                assert play('reed137')[:2]==[1,36000]
                for key,digest in [
                    ('62','f4ac4bdbba7492a5a75c31b186642cd0e762c812f2b18809a4e803a775f319e4'),
                    ('69','773a7c2f7901efe187750dff2b0b6402f72042bf5d3839c4202b7fc2f40c0862')]:
                    page.select_option('#take',key)
                    samples=page.evaluate('Array.from(note(Number(take.value)))')
                    assert hashlib.sha256(struct.pack('>12000h',*samples)).hexdigest()==digest
                    assert play('reed137')[:2]==[1,12000]
            if path=='r126.html':
                expect(page.locator('#bins li')).to_have_count(8)
                expect(page.locator('#call')).to_contain_text('half-beat 2 ')
                page.select_option('#omit','4')
                expect(page.locator('#call')).to_contain_text('half-beat 5 ')
                energy=page.locator('#bins li').all_text_contents()
                page.select_option('#tap','1')
                assert energy==page.locator('#bins li').all_text_contents()
                for kind in ('gap-input','gap-solo','gap-mix'):
                    assert play(kind)[:2]==[2,96000]
                page.select_option('#tap','2')
                page.wait_for_function('node.stopped')
                play('gap-input')
                page.click('#reveal')
                expect(page.locator('#call')).to_contain_text('Match.')
                page.wait_for_function('node.stopped')
                page.click('#shuffle')
                play('gap-mix')
            if path=='r104.html':
                expect(page.locator('#bars button')).to_have_count(8)
                assert play('halo')[:2]==[1,96000]
                page.click('#bars button:nth-child(3)')
                expect(page.locator('#detail')).to_contain_text('Local pulse only')
                page.click('#all')
                page.wait_for_function('starts===2')
                assert page.evaluate('node.buffer.length===768000')
            if not path:
                assert play('dry')[:2]==[1,240000]
                assert play('route')[:2]==[2,288000]
                page.select_option('#tail','1')
                assert play('route')[:2]==[1,240000]
                page.select_option('#ram','1')
                assert play('route')[:2]==[2,336000]
                assert play('recovery')[:2]==[1,240000]
            if path in ('r40.html','r41.html'):
                selector='#attempt' if path=='r40.html' else '#case'
                for i in range(5):
                    page.select_option(selector,index=i)
                    pitch=float(page.inner_text('#pitch').split()[0])
                    assert abs(play('voice')[2]-pitch/2)<2
                if selector=='#case': assert play('mix')[1]==65536
            if path=='r44.html':
                for mode in 'TUI':
                    page.click('#pick'+mode)
                    for key,n in [('Home',24000),('End',65536)]:
                        page.press('#stage',key)
                        assert play('stage')[1]==n
                page.locator('summary').filter(has_text='What survives').click()
                assert play('edit')[1]==72000
                assert play('mix')[1]==65536
            page.press('#sound','Space')
            expect(page.locator('#sound')).to_have_text('Enable sound')
            page.wait_for_function("node.stopped && node.context.state==='closed'")
            assert page.evaluate('document.documentElement.scrollWidth')==width
            expect(page.locator('nav a')).to_have_count(1)
            expect(page.locator('nav a')).to_have_text('miniMIDI')
            expect(page.locator('nav a svg')).to_have_count(1)
            page.route('**/minimidi',lambda route:route.fulfill(body='Menu'))
            if width==360: page.click('nav svg')
            else: page.press('nav a','Enter')
            expect(page).to_have_url(base+'minimidi')
            assert not errors,errors
            print(path or 'index',width,'passed')
            page.close()
    browser.close()
