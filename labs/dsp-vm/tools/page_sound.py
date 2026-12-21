"""One opt-in monitor for the served lab, including generated reports and offline Tide."""
from pathlib import Path
import re

WEB = Path("web")
BUTTON = """<button type="button" id="soundToggle" aria-pressed="false">
<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"
 stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
<path d="M3 9h4l5-4v14l-5-4H3z"/><path class="cross" d="m16 10 5 5m0-5-5 5"/>
<path class="waves" d="M16 9q3 3 0 6m3-9q6 6 0 12"/></svg>Enable sound</button>
<div hidden role="status" id="soundHint">Sound is off. Choose Enable sound in the header.</div>"""
PREVIEWS = {"capacity", "comparison", "demos", "pool", "spread", "streaming",
            "sweep", "voices", "dsp-buffer-review"}


def with_sound(filename, html):
    name = Path(filename).stem
    if name == "undertow":
        html = html.replace("<nav>", "<header><nav>", 1).replace("</nav>", "</nav></header>", 1)
    if name == "tide":
        html = html.replace('id="home">', 'id="home" href="/minimidi">', 1)
    if name == "sweep":
        html = html.replace("This offline viewer is silent.", "The preview applies the plotted controls to a short stereo phrase.")
    if name == "dsp-buffer-review":
        # This local note has no committed source. Replace only the header
        # we added last time, preserving any subsequent edits to the draft.
        html = re.sub(r"<!-- monitor -->.*?<!-- /monitor -->", "", html, count=1, flags=re.S)
        html = html.replace("<header>", """<header><!-- monitor --><div class="brand">
<a href="/minimidi" aria-label="miniMIDI Labs" style="display:inline-flex;align-items:center;gap:8px;font-weight:700;text-decoration:none;color:inherit">
<svg width="35" height="24" viewBox="0 0 35 24" aria-hidden="true"><path d="M2 10v4M8 5v14M14 2v20M20 9v6M26 4v16M32 9v6" stroke="currentColor" stroke-width="3" stroke-linecap="round"/></svg>miniMIDI</a>
<a href="demos.html" style="color:inherit">All demos</a></div><!-- /monitor -->""", 1)
    html = html.replace('<a href="/minimidi">', '<a href="/minimidi" aria-label="miniMIDI Labs">')
    home = re.search(r'<a [^>]*href="/minimidi"[^>]*>\s*<svg[^<]*>.*?</svg\s*>\s*miniMIDI\s*</a\s*>',html,re.S)
    if not home or html.count('href="/minimidi"') != 1:
        raise ValueError(f"{name} needs a single Labs symbol and wordmark link")
    pos = home.end()
    if name not in {"comparison","sweep","voices","spread","streaming","undertow","tide","dsp-buffer-review"}:
        pos = html.index("</div>",pos) + len("</div>")
    # Inline the gate so even Glass Tide's self-contained download has it before any UI scripts.
    controls = BUTTON + "\n<style>" + (WEB/"sound.css").read_text() + "</style>\n"
    controls += "<script>" + (WEB/"sound.js").read_text() + "</script>\n"
    if name in PREVIEWS:
        controls += f'<script type="module" src="preview.js" id="previewPage" data-page="{name}"></script>\n'
    return html[:pos] + controls + html[pos:]
