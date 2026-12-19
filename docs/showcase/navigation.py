"""Link existing demo wordmarks to the gallery in the Pages build only."""

from pathlib import Path
import re
import sys


def link_home(page, html):
    home = "../" * (len(page.parts) - 1) or "./"
    link = f'href="{home}" aria-label="miniMIDI Labs"'
    plain = f'<a {link} style="color:inherit;text-decoration:none">'
    # The protected workbenches have their own index. Leave their sources intact.
    html = html.replace('href="/minimidi"', f'href="{home}"')
    name = page.as_posix()
    if name == "dsp-vm/tide.html":
        return html.replace("$('home').href='/minimidi'", f"$('home').href='{home}'")
    if name == "studio/index.html":
        # Perform still routes internally to #home. Use the hosted APC simulator
        # so its relative home link resolves, unlike an embedded blob URL.
        return html.replace('class="brand" href="#home"', f'class="brand" {link}').replace(
            'href="APC.HTM"', 'href="apc.html"'
        )

    # Preserve the flex layout and the original SVG inside each link.
    start, header, rest = html.partition("<header")
    if not header:
        return html
    head, end, tail = rest.partition("</header>")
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
