"""Bundle the same player for local download and the Pico read-only drive."""
from pathlib import Path
import re
root = Path("web/live")
page = (root / "index.html").read_text()
for script in re.findall(r'<script defer src="(.+?)"></script>', page):
    js = (root / script.split("?")[0]).read_text().replace('</script',r'<\/script')
    page = page.replace(f'<script defer src="{script}"></script>', '')
    page = page.replace('</body>', '<script>\n' + js + '\n</script>\n</body>')
page = re.sub(r'<link rel="stylesheet" href="live.css[^"]*">', lambda _: '<style>' + (root/'live.css').read_text() + '</style>',page)
page = re.sub('<a id="offline".+?</a>', '', page)
Path('build/live/APC-Live.html').write_text(page)
(root / "APC-Live.html").write_text(page)
