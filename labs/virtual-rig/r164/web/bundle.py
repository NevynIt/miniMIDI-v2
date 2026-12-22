import base64,hashlib,pathlib,json
root=pathlib.Path(__file__).resolve().parents[1]
def data(file):
    return base64.b64encode((root/file).read_bytes()).decode()
script=(root/'web/sound.js').read_text()+'\n'
script+='const archive='+json.dumps([data('reference/Crossing.mmp'),data('build/check.wasm'),data('build/player.wasm')])+'\n'
script+=(root/'web/view.js').read_text()
page=(root/'web/index.html').read_text()
css=(root/'web/style.css').read_text()+(root/'web/sound.css').read_text()
for i in ['web/Space-LICENSE.txt','runtime/vendor/r159/LICENSE','runtime/vendor/r159/NOTICE.md','runtime/vendor/r157/GRIDPICO-LICENSE']:
    css+='\n/*\n'+(root/i).read_text().replace('*/','* /')+'\n*/\n'
page=page.replace('@@font@@',data('web/Space.woff2')).replace('@@css@@',css)
page=page.replace('@@digest@@',base64.b64encode(hashlib.sha256(script.encode()).digest()).decode())
assert '</script' not in script
(root/'build/Crossing.html').write_text(page.replace('@@script@@',script))
