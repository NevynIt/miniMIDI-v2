"""Muted, local browser. AudioBuffer inspection only."""
from playwright.sync_api import sync_playwright,expect
from pathlib import Path
import json

def drive(page):
    page.set_default_timeout(4500)
    page.click('#start')
    expect(page.locator('#show')).to_contain_text('3 keys held')
    page.uncheck('#part2')
    page.uncheck('#part3')
    page.click('#apply')
    expect(page.locator('#show')).to_contain_text('Revision 2')
    page.check('#part2')
    page.check('#part3')
    page.select_option('#room','1')
    page.click('#apply')
    expect(page.locator('#show')).to_contain_text('Revision 3')
    expect(page.locator('#show')).to_contain_text('Long')
    page.click('#stale')
    expect(page.locator('#verdict')).to_contain_text('old revision')
    page.click('#cut')
    page.select_option('#room','0')
    page.click('#apply')
    expect(page.locator('#verdict')).to_contain_text('missing C')
    expect(page.locator('#show')).to_contain_text('Revision 3')
    page.click('#dry')
    expect(page.locator('#show')).to_contain_text('Dry only')
    page.click('#cut')
    page.click('#mix')
    expect(page.locator('#show')).to_contain_text('Full mix')
    page.click('#apply')
    expect(page.locator('#show')).to_contain_text('Revision 4')
    page.wait_for_function("document.querySelector('#meter3').innerText.match(/^[1-9]/)")
    for i in range(4):
        page.click(f'#solo{i}')
        expect(page.locator(f'#solo{i}')).to_have_attribute('aria-pressed','true')
        page.wait_for_timeout(280 if i!=3 else 2800)
    page.wait_for_function("""() => [0,1,2,3].every(i=>
        /peak [1-9]/.test(document.querySelector('#meter'+i).textContent))""",timeout=8500)
    page.click('#mix')
    expect(page.locator('#show')).to_contain_text('Full mix')

if __name__=='__main__':
    with sync_playwright() as pw:
        browser=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
        for width in (360,1280):
            p=browser.new_page(viewport=dict(width=width,height=950))
            errors=[]
            p.on('pageerror',lambda e: errors.append(str(e)))
            p.add_init_script('''window.count=0; const old=AudioBufferSourceNode.prototype.start;
              AudioBufferSourceNode.prototype.start=function(...args){
                window.node=this;count++;return old.apply(this,args);
              }''')
            p.goto('http://127.0.0.1:8102/r144.html')
            drive(p)
            assert p.evaluate('count===0')
            p.click('#sound')
            assert p.evaluate('count===0')
            p.click('#listen')
            p.wait_for_function('count===1')
            assert p.evaluate('node.buffer.numberOfChannels===2 && node.buffer.getChannelData(0).some(x=>Math.abs(x)>.01)')
            p.click('#sound')
            p.wait_for_function("node.context.state==='closed'")
            print(width,p.locator('#show').inner_text())
            assert p.evaluate('document.documentElement.scrollWidth')==width
            p.click('#panic')
            expect(p.locator('#verdict')).to_have_text('Silent')
            p.route('**/minimidi',lambda r:r.fulfill(body='menu'))
            p.press('nav a','Enter')
            expect(p).to_have_url('http://127.0.0.1:8102/minimidi')
            assert not errors,errors
            p.close()
        browser.close()
