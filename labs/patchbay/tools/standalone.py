"""Create a file:// version of the same editor. No server, npm runtime or CDN."""
import base64
import json
import re
from pathlib import Path

dist = Path(__file__).resolve().parents[1] / "dist"


def script(name):
    text = (dist / name).read_text()
    text = re.sub(r"^import .*?['\"]\./[^'\"]+['\"];?\s*$", "", text, flags=re.M)
    return re.sub(r"^export ", "", text, flags=re.M)


engine = script("engine.js")
processor = engine + "\n" + script("processor.js")
binary = base64.b64encode((dist / "patchbay.wasm").read_bytes()).decode()
setup = f"""
window.patchBinary = Uint8Array.from(atob('{binary}'), c=>c.charCodeAt(0))
window.patchProcessor = 'data:text/javascript,' + encodeURIComponent({json.dumps(processor)})
"""
html = (dist / "index.html").read_text()
html = html.replace('<link rel="stylesheet" href="./style.css">',
                    '<style>' + (dist / "style.css").read_text() + '</style>')
html = html.replace('<link rel="stylesheet" href="./sound.css">',
                    '<style>' + (dist / "sound.css").read_text() + '</style>')
html = html.replace('<script src="./sound.js"></script>',
                    '<script>' + script('sound.js') + '</script>')
html = html.replace('<script type="module" src="./app.js"></script>',
                    '<script type="module">\n' + '\n'.join(
                        [setup, engine, script("rig.js"), script("app.js")]) + '\n</script>')
notice = (dist.parents[2] / "LICENSE").read_text()
(dist / "Patchbay.html").write_text(html.replace("</head>", "<!--\n" + notice + "-->\n</head>"))
