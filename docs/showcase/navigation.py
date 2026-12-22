"""Link existing demo wordmarks to the gallery in the Pages build only."""

from pathlib import Path
import json
import re
import sys


def studio_languages(html):
    """Keep the bilingual desk self-contained, including offline simulation."""
    src = Path(__file__).parent
    translations = json.loads((src / "studio-it.json").read_text())
    script = (src / "studio-language.js").read_text().replace(
        "/* ITALIAN_CATALOG */ {}", json.dumps(translations, ensure_ascii=False)
    )
    picker = """
        <select id="studio-language" aria-label="Language">
          <option value="en" lang="en">English</option>
          <option value="it" lang="it">Italiano</option>
        </select>"""
    style = """<style>
      #deck #studio-language { padding:8px 10px; font-size:14px; background:#fff; }
      #deck .top > .row { margin-left:auto; }
      #deck .top { justify-content:flex-start; gap:12px; }
      html[lang=it] #home .set .subtitle { font-size:clamp(11px,1vw,13px); }
      @media(max-width:900px) {
        #deck .brand { width:auto; }
        #deck .top > .row { margin-left:0; width:100%; }
        #deck #studio-language { margin-left:auto; }
      }
      @media(max-width:420px) {
        #deck .brand { font-size:18px; }
        #deck .top { gap:8px; }
        #deck #studio-language { padding:7px; }
      }
    </style>
    """
    brand = html.index("</a>", html.index('<a class="brand"')) + len("</a>")
    html = html[:brand] + picker + html[brand:]
    html = html.replace("</head>", style + "</head>", 1)
    # Keep confirm() synchronous and local to the desk's own prompts.
    html = html.replace("!confirm(", "!window.studioConfirm(")
    return html.replace("</body>", f"<script>{script}</script>\n</body>")


def link_home(page, html):
    home = "../" * (len(page.parts) - 1) or "./"
    link = f'href="{home}" aria-label="miniMIDI Labs"'
    plain = f'<a {link} style="color:inherit;text-decoration:none">'
    # The protected workbenches have their own index. Leave their sources intact.
    html = html.replace('href="/minimidi"', f'href="{home}"')
    name = page.as_posix()
    if name == "object-store/index.html":
        # The private card ZIP stays on the bench. Pages serves the same player in mMedia.
        html = html.replace(
            'href="https://ai.dweomyr.it/minimidi/mmedia/R115.zip" download>Get R115 Studio · 10 MB ZIP',
            'href="../mmedia/#r115">Open Night Keys in mMedia',
        ).replace("Play Night Keys offline", "Play Night Keys in the browser").replace(
            "Unzip the studio and open miniMIDI / R115-01 / START.HTM.", "Open Night Keys in mMedia."
        )
    if name == "dsp-vm/tide.html":
        return html.replace("$('home').href='/minimidi'", f"$('home').href='{home}'")
    if name == "studio/index.html":
        # Perform still routes internally to #home. Use the hosted APC simulator
        # so its relative home link resolves, unlike an embedded blob URL.
        html = html.replace('class="brand" href="#home"', f'class="brand" {link}').replace(
            'href="APC.HTM"', 'href="apc.html"'
        )
        return studio_languages(html)

    # Preserve the flex layout and the original SVG inside each link.
    start, header, rest = html.partition("<header")
    if not header:
        return html
    head, end, tail = rest.partition("</header>")
    if f'href="{home}"' in head:
        return html
    if '<div class="brand">' in head:
        head = re.sub(r'<div class="brand">(?!\s*<a\b)(.*?)</div>',
                      rf'<a class="brand" {link} style="color:inherit;text-decoration:none">\1</a>',
                      head, count=1, flags=re.S)
    elif page.parent.name == "patchbay":
        head = head.replace("<h1>", plain + "<h1>").replace("</h1>", "</h1></a>")
    elif page.parent.name == "studio":
        head = re.sub(r"∿\sminiMIDI(?: Studio)?", lambda m: plain + m[0] + "</a>", head, count=1)
    elif name in {"atlas.html", "probe-hub/wiring.html", "sequencer/night-train.html"}:
        head = head.replace("miniMIDI", plain + "miniMIDI</a>", 1)
    return start + header + head + end + tail


if __name__ == "__main__":
    root = Path(sys.argv[1])
    for path in root.rglob("*.html"):
        if path != root / "index.html":
            path.write_text(link_home(path.relative_to(root), path.read_text()))
