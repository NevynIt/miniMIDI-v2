from pathlib import Path
import base64, html, json
root = Path(__file__).resolve().parent
def read(name):
    return (root/name).read_text()
def standalone():
    code = '\n'.join(read(f+'.js') for f in ('sound','zip','core','render','ui')).replace('export function soundToggle','function soundToggle')
    notices = '\n'.join(read(f) for f in ('LICENSE','TOOLS-LICENSE','fflate.txt'))
    return (read('page.html').replace('@CODE@',code).replace('@ZIP@',read('fflate.js'))
            .replace('@LICENSE@',html.escape(notices))
            .replace('@PLAYER@',base64.b64encode((root/'player.wasm').read_bytes()).decode()))
if __name__=="__main__":
    (root/'index.html').write_text(standalone())

def integrate(page):
    # The existing server exposes only / and the logo. Select before either app starts.
    first, lib, app = standalone().split('<script>')
    css,body=first.split('</style>')
    script = ('if(location.search==="?exchange"){document.title="Night Crossing · miniMIDI";'
              'document.head.querySelector("style").textContent='+json.dumps(css.split('<style>')[1])+
              ';document.body.innerHTML='+json.dumps(body)+';\n'+lib.split('</script>')[0]+
              ';\n'+app.split('</script>')[0]+'\n}else{\n')
    assert page.count('<script>') == 1 and 'Night Crossing' not in page
    page=page.replace('<main class="wrap">','<main class="wrap"><a style="display:inline-block;margin-top:16px;color:#0b655b;font-weight:bold" href="?exchange">Circuit exchange · Tracks ↔ Rhythm ↔ miniMIDI →</a>')
    before, after = page.rsplit('</script>',1)
    return before.replace('<script>', '<script>'+script)+'\n}</script>'+after
