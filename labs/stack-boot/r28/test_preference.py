"""Muted, isolated browser profile with two same-origin tabs."""
from playwright.sync_api import sync_playwright, expect

base = 'http://127.0.0.1:8102/'


def check(page, enabled):
    button = page.locator('#sound')
    expect(button).to_have_text('Mute sound' if enabled else 'Enable sound')
    expect(button).to_have_attribute('aria-pressed', str(enabled).lower())
    assert page.evaluate('[...document.querySelectorAll("[data-preview]")].every(b=>b.disabled===!'+str(enabled).lower()+')')


with sync_playwright() as pw:
    browser = pw.chromium.launch(args=['--no-sandbox', '--mute-audio'])
    profile = browser.new_context()
    profile.add_init_script("""window.starts=0;
        const start=AudioBufferSourceNode.prototype.start;
        AudioBufferSourceNode.prototype.start=function(...args){
          window.node=this; starts++; return start.apply(this,args);
        };""")
    a,b = profile.new_page(),profile.new_page()
    a.goto(base)
    b.goto(base+'r44.html')
    check(a,False)
    assert a.evaluate("localStorage.getItem('minimidi.sound')") is None
    a.evaluate("localStorage.setItem('draft','keep')")
    a.click('#sound')
    check(b,True)
    assert b.evaluate("localStorage.getItem('minimidi.sound')") == 'on'
    for path in ('r40.html','r41.html','r44.html',''):
        b.goto(base+path,wait_until='networkidle')
        check(b,True)
        assert b.evaluate('starts')==0
        b.locator('[data-preview]').first.click()
        b.wait_for_function('starts===1')
    a.click('#sound')
    check(b,False)
    b.wait_for_function("node.context.state==='closed'")
    assert b.evaluate("localStorage.getItem('minimidi.sound')") == 'off'
    b.reload()
    check(b,False)
    b.click('#sound')
    check(a,True)
    b.click('#sound')
    check(a,False)
    for value in ('on','off','on','invalid'):
        a.evaluate("v=>{localStorage.setItem('minimidi.sound',v);dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))}",value)
        check(a,value=='on')
        check(b,value=='on')
    assert a.evaluate("starts===0 && localStorage.getItem('draft')==='keep'")
    blocked = profile.new_page()
    blocked.add_init_script("""Object.defineProperty(window,'localStorage',{get(){throw new DOMException('blocked','SecurityError')}})""")
    blocked.goto(base+'r41.html')
    check(blocked,False)
    blocked.click('#sound')
    check(blocked,True)
    blocked.click('[data-preview=mix]')
    blocked.wait_for_function('starts===1')
    blocked.click('#sound')
    check(blocked,False)
    blocked.wait_for_function("node.context.state==='closed'")
    browser.close()
    print('Shared preference, navigation, pageshow, remote mute and blocked storage passed')
