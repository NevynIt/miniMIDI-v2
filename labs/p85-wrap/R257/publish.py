from pathlib import Path
import shutil
root = Path('/workspace/labs/apc-emulator/labs/apc-emulator/web/p85-wrap')
page = root/'index.html'
html = page.read_text()
link = '<a href="i02.html" style="color:inherit">MIDI trace</a>'
assert '<button id="sound">' in html
shutil.copyfile('out/i02.html',root/'i02.html')
if link not in html:
    page.write_text(html.replace('<button id="sound">',link+'<button id="sound">',1))
