from pathlib import Path
import base64, json
root = Path(__file__).resolve().parent

def demo():
    wasm = base64.b64encode((root/'replay.wasm').read_bytes()).decode()
    return (root/'view.html').read_text().replace('@TRACE@', wasm)

def integrate(page):
    html,code=demo().split('<script>')
    css,body=html.split('<body>')
    css=css.split('<style>')[1].split('</style>')[0]
    code=code.split('</script>')[0]
    launch=('if(location.search==="?objects"){document.title="Pinned revisions · miniMIDI";'
            'document.head.querySelector("style").textContent='+json.dumps(css)+
            ';document.body.innerHTML='+json.dumps(body)+';\n'+code+'\n}else ')
    assert page.count('<script>if(location.search===')==1 and 'href="?objects"' not in page
    page=page.replace('<main class="wrap">','<main class="wrap"><a style="display:inline-block;margin:16px 18px 0 0;color:#0b655b;font-weight:bold" href="?objects">Object handles · Follow a save →</a>')
    return page.replace('<script>if(location.search===','<script>'+launch+'if(location.search===')

if __name__=='__main__':
    (root/'index.html').write_text(demo())
