"""Generate the searchable page directory from the public build or the Labs origin."""

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from html import escape
from html.parser import HTMLParser
import json
from pathlib import Path
import re
from string import Template
import sys
from urllib.error import HTTPError, URLError
from urllib.parse import quote, urljoin, urlsplit
from urllib.request import build_opener, HTTPRedirectHandler, Request

if __package__:
    from .timeline import DESCRIPTIONS, commit_times
else:
    from timeline import DESCRIPTIONS, commit_times

GROUPS = (
    ("Play and perform", "Suona ed esegui", {
        "studio": "Studio", "crossing-1.5": "Crossing 1.5 Studio",
        "apc-emulator": "APC Emulator", "sequencer": "Sequencer",
        "usb-descriptors": "USB & Studio", "circuit-tracks": "Circuit Tracks Player",
    }),
    ("Make sounds and patches", "Crea suoni e collegamenti", {
        "dsp-vm": "DSP-VM", "patchbay": "Patchbay", "lua-runtime": "Lua Runtime",
        "mmedia": "mMedia",
    }),
    ("Build, simulate and inspect", "Progetta, simula e ispeziona", {
        "configurator": "Hardware Designer", "virtual-rig": "Virtual Rig",
        "stack-boot": "Stack Boot", "audio-buffers": "Audio Buffers",
        "object-store": "Object Store", "probe-hub": "Probe Hub", "webcam": "Bench camera",
    }),
    ("Reference and downloads", "Documentazione e download", {
        "contracts": "Contracts", "cpp": "C++ Library", "atlas.html": "Firmware Atlas",
        "firmware": "Firmware downloads",
    }),
    ("Parked and retired", "In pausa e archiviati", {
        "config-compiler": "Config Compiler · Parked", "parser-engine": "Parser Engine · Parked",
        "synth-engine": "Synth Engine · Retired", "fixed-point": "Fixed Point · Retired",
        "diagnostics": "Diagnostics · Retired",
    }),
)

# Entry points that are linked from generated menus or use a client-side navigation state.
LABS_PAGES = {
    "usb-descriptors/circuit/": "Circuit Tracks Player · Listening Room",
    "apc-emulator/standard/": "APC Standard · Rack editor",
    "apc-emulator/standard/usb/": "APC Live · USB & Web MIDI",
    "apc-emulator/standard/native/": "Native Module Workbench",
    "apc-emulator/standard/inventory.html": "Standard · Module inventory",
    "apc-emulator/standard/planner.html": "Standard · Rack planner",
    "virtual-rig/Stack.html": "Virtual Rig · Stack",
    "audio-buffers/tape.html": "SD tape recorder",
    "sequencer/Afterimage.html": "Afterimage",
    "sequencer/Afterimage-AB.html": "Afterimage A/B",
    "probe-hub/wiring-explorer.html": "R9 wiring explorer",
    "probe-hub/bench-map.html": "Three-board wiring map",
    "apc-emulator/map.html": "APC · Page chooser",
    "apc-emulator/r85.html": "APC · Files under sustain",
    "apc-emulator/r94/": "APC · Reed on three surfaces",
    "apc-emulator/set.html": "APC · Sampled set",
    "apc-emulator/surfaces.html": "APC Surfaces",
    "usb-descriptors/studio/": "miniMIDI Studio",
    "virtual-rig/r11/": "Virtual Rig · MIDI room",
    "virtual-rig/r48/": "Virtual Rig · Frame rehearsal",
    "virtual-rig/r89/": "Virtual Rig · Patch views",
    "virtual-rig/three/": "Virtual Rig · Three tabs",
    "cpp/demo/": "C++ Library browser demo",
    "configurator/hardware-design/controllers/": "MIDI Controller Panels",
    "configurator/hardware-design/webtracks/": "Web Tracks",

}
LABS_FEATURED = (
    ("usb-descriptors/circuit/", "Circuit Tracks Player", "Lettore Circuit Tracks",
     "Playlist, individual projects and the built-in Signal Steps demo.",
     "Playlist, singoli progetti e il brano demo Signal Steps."),
    ("apc-emulator/standard/usb/", "APC Live · USB & Web MIDI", "APC Live · Lettore Web MIDI",
     "Play the instrument in the browser or connect an APC controller.",
     "Suona nel browser o collega un controller APC."),
    ("configurator/hardware-design/wizard.html", "Setup wizard", "Configurazione guidata",
     "Choose a musical goal, test a rack and generate a Pico or Pico 2 UF2.",
     "Scegli un obiettivo musicale, prova un rack e genera un file UF2 per Pico o Pico 2."),
)
PUBLIC_FEATURED = (
    ("studio/", "miniMIDI Studio", "miniMIDI Studio",
     "Play the built-in sets and edit the instruments, sequence and routing.",
     "Suona i brani inclusi e modifica strumenti, sequenza e collegamenti."),
    ("circuit-tracks/", "Circuit Tracks Player", "Lettore Circuit Tracks",
     "Playlist, individual projects and the built-in Signal Steps demo.",
     "Playlist, singoli progetti e il brano demo Signal Steps."),
    ("crossing-1.5/", "Crossing 1.5 Studio", "Crossing 1.5 Studio",
     "General MIDI, scene editing and stereo tape.",
     "General MIDI, modifica delle scene e registratore stereo."),
)

# These section links express a different task on the same document.
SECTIONS = (
    ("object-store/#studio", "Studio over USB"),
    ("object-store/#saves", "Save and snapshot"),
    ("object-store/#restore", "Restore from a snapshot"),
    ("apc-emulator/live/#pads", "APC Live · Drum pads"),
)
LABS_SECTIONS = (
    ("apc-emulator/standard/usb/?mode=web", "APC Live · Web MIDI only"),
    ("apc-emulator/live/#brightness", "APC Live · Pad brightness"),
    ("mmedia/#compare", "mMedia · Compare sounds"),
    ("mmedia/#r90", "mMedia · Circuit library"),
    ("usb-descriptors/#solo", "USB · Studio + Solo"),
    ("usb-descriptors/#concert", "Afterglow · Concert"),
    ("usb-descriptors/#roles", "USB roles"),
    ("usb-descriptors/#hub", "USB hub"),
    ("usb-descriptors/#timing", "USB latency"),
    ("usb-descriptors/#sessions", "USB reconnect"),
    ("usb-descriptors/#weact", "USB · WeAct Studio"),
)
MODULES = {route: name for _, _, group in GROUPS for route, name in group.items()}
PRIVATE_PATH = re.compile(r"(?:[\w.%+~-]+/)*(?:[\w.%+~-]+\.html)?$", re.ASCII)


class Page(HTMLParser):
    def __init__(self, source):
        super().__init__(convert_charrefs=True)
        self.title = ""
        self.links = []
        self.in_title = False
        self.listing = False
        self.description = ""
        self.description_it = ""
        self.intro = ""
        self.paragraph = None
        self.feed(source)

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "meta" and attrs.get("name", "").lower() == "description":
            self.description = attrs.get("content") or ""
            self.description_it = attrs.get("data-it") or ""
        if tag == "p" and not self.intro:
            self.paragraph = []
        if tag == "title":
            self.in_title = True
        if tag == "a" and attrs.get("href") and "download" not in attrs:
            self.links.append(attrs["href"])

    def handle_data(self, data):
        if self.paragraph is not None:
            self.paragraph.append(data)
        if self.in_title:
            self.title += data

    def handle_endtag(self, tag):
        if tag == "p" and self.paragraph is not None:
            intro = sentence("".join(self.paragraph))
            if len(intro) >= 32 and not re.search(
                r"^(?:loading|enable sound|sound is (?:off|muted)|press (?:play|start)|choose a demo|all labs)\b",
                intro, re.I,
            ):
                self.intro = intro
            self.paragraph = None
        if tag == "title":
            self.in_title = False
            self.title = " ".join(self.title.split())
            self.listing = self.title.startswith("Directory listing for ")


def sentence(value):
    clean = " ".join(value.split())
    first = re.split(r"(?<=[.!?]) (?=[A-ZÀ-Ü])", clean, maxsplit=1)[0]
    if not first or len(first) > 230:
        return ""
    return first if first.endswith((".", "!", "?")) else first + "."


def canonical(route):
    return route.removesuffix("index.html") if route == "index.html" or route.endswith("/index.html") else route


def public_pages(root):
    pages = {}
    for file in sorted(root.rglob("*.html")):
        path = file.relative_to(root).as_posix()
        if path in {"index.html", "directory.html", "404.html"}:
            continue
        with file.open(encoding="utf-8", errors="replace") as stream:
            page = Page(stream.read(64 * 1024))
        pages[canonical(quote(path))] = page
    return pages


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def labs_pages(origin, headers, legacy=None):
    """Read published HTML links. Never follow off-site URLs or call device APIs."""
    opener = build_opener(NoRedirect)
    known_roots = {path for path in MODULES if "." not in path}
    base = origin.rstrip("/") + "/"

    def resolve(link, source=""):
        url = urlsplit(urljoin(base + source, link))
        prefix = urlsplit(base)
        local = (url.scheme, url.netloc) == (prefix.scheme, prefix.netloc)
        hosted = url.scheme == "https" and url.netloc == headers.get("Host")
        if not (local or hosted) or not url.path.startswith(prefix.path):
            return None
        path = canonical(url.path.removeprefix(prefix.path))
        parts = path.split("/")
        if parts[0] not in known_roots or "api" in parts:
            return None
        if len(parts) == 1:
            path += "/"
        return path if PRIVATE_PATH.fullmatch(path) else None

    def read(route):
        try:
            with opener.open(Request(base + route, headers=headers), timeout=6) as result:
                if result.headers.get_content_type() == "text/html":
                    page = Page(result.read(2 * 1024 * 1024).decode("utf-8", errors="replace"))
                    if not page.listing and page.title and not page.title.startswith("Error response"):
                        return route, page, page.links
        except HTTPError as error:
            location = error.headers.get("Location", "")
            if location and error.code in {301, 302, 307, 308}:
                return route, None, [location]
        except (URLError, TimeoutError):
            print(f"Could not read {route}", file=sys.stderr)
        return route, None, []

    pending = {route + "/" for route in known_roots} | LABS_PAGES.keys()
    if legacy:
        pending.update(filter(None, (resolve(link) for link in Page(legacy.read_text()).links)))
    pages, checked = {}, set()
    with ThreadPoolExecutor(max_workers=8) as pool:
        while pending:
            checked.update(pending)
            next_paths = set()
            for route, page, links in pool.map(read, sorted(pending)):
                if page:
                    page.title = LABS_PAGES.get(route, page.title)
                    pages[route] = page
                next_paths.update(filter(None, (resolve(link, route) for link in links)))
            pending = next_paths - checked
    return pages


def text_pair(en, it):
    return f'<span lang="en">{escape(en)}</span><span lang="it">{escape(it)}</span>'


def anchor(path, title):
    return f'<a href="{escape(path, quote=True)}">{escape(title)}</a>'


def entry_description(route, title, page, featured):
    if route in featured:
        return text_pair(*featured[route])
    if route in DESCRIPTIONS:
        return escape(DESCRIPTIONS[route])
    if page and (en := sentence(page.description) or page.intro):
        it = sentence(page.description_it)
        return text_pair(en, it) if it else escape(en)
    return text_pair(f"Open {title.rstrip('.')} in the browser.",
                     f"Apri {title.rstrip('.')} nel browser.")


def render_timeline(entries, descriptions, revision, private):
    dates = commit_times(entries, revision, private)
    ordered = sorted(entries, key=lambda route: (
        -dates[route].timestamp() if route in dates else float("inf"),
        entries[route].casefold(), route,
    ))
    rows = []
    for route in ordered:
        title = entries[route] or route
        if route in dates:
            stamp = dates[route]
            date = f'<time datetime="{stamp.isoformat()}">{stamp:%Y-%m-%d · %H:%M} UTC</time>'
        else:
            date = text_pair("Commit date unavailable", "Data del commit non disponibile")
        rows.append(f'<li><div class="date">{date}</div><div><h3>{anchor(route, title)}</h3>'
                    f'<p>{descriptions[route]}</p><small>{escape(route)}</small></div></li>')
    return "".join(rows)


def render(pages, private=False, revision="HEAD"):
    entries = {route: page.title for route, page in pages.items()}
    for module, name in MODULES.items():
        if module + "/" in entries:
            entries[module + "/"] = name

    for route, title in SECTIONS + (LABS_SECTIONS if private else ()):
        if re.split(r"[?#]", route, maxsplit=1)[0] in pages:
            entries[route] = title
    if not private:
        entries["./#firmware"] = "Pico and Pico 2 UF2 downloads"
    featured_descriptions = {path: (en, it) for path, _, _, en, it in (*LABS_FEATURED, *PUBLIC_FEATURED)}
    descriptions = {
        route: entry_description(route, title or route, pages.get(route), featured_descriptions)
        for route, title in entries.items()
    }
    by_module = defaultdict(dict)
    for route, title in entries.items():
        module = "firmware" if route == "./#firmware" else route.split("/")[0]
        by_module[module][route] = title

    groups, navigation = [], []

    def section(en, it, modules):
        blocks = []
        for module, name in modules.items():
            items = by_module.pop(module, {})
            if not items:
                continue
            root = module if module in items else module + "/"
            title = anchor(root, name) if root in items else escape(name)
            summary = f'<p class="workbench-description">{descriptions[root]}</p>' if root in items else ""
            children = [(path, label) for path, label in items.items() if path != root]
            details = ""
            if children:
                rows = "".join(
                    f'<li>{anchor(path, label or path)}<p>{descriptions[path]}</p>'
                    f'<small>{escape(path)}</small></li>'
                    for path, label in sorted(children, key=lambda row: ((row[1] or row[0]).casefold(), row[0]))
                )
                details = (f'<details><summary>{text_pair("Subpages", "Sottopagine")} '
                          f'<span class="count">{len(children)}</span></summary><ul>{rows}</ul></details>')
            blocks.append(f'<article><h3>{title}</h3>{summary}{details}</article>')
        if blocks:
            identifier = f"group-{len(groups) + 1}"
            label = text_pair(en, it)
            navigation.append(f'<a href="#{identifier}">{label}</a>')
            groups.append(f'<section id="{identifier}"><h2>{label}</h2><div class="grid">{"".join(blocks)}</div></section>')

    for en, it, modules in GROUPS:
        section(en, it, modules)
    if by_module:
        section("More published pages", "Altre pagine pubblicate", {module: module for module in sorted(by_module)})
    featured = "".join(
        f'<a href="{escape(path)}"><strong>{text_pair(en, it)}</strong><span>{text_pair(desc, desc_it)}</span></a>'
        for path, en, it, desc, desc_it in (LABS_FEATURED if private else PUBLIC_FEATURED) if path in pages
    )
    template = Template(Path(__file__).with_name("directory.html").read_text())
    return template.substitute(
        featured=featured, nav="".join(navigation), groups="".join(groups), total=len(pages),
        timeline=render_timeline(entries, descriptions, revision, private),
        brand="/minimidi/" if private else "./",
        other="https://nevynit.github.io/miniMIDI-v2/" if private else "./",
        other_label=text_pair("Public gallery" if private else "Gallery", "Galleria pubblica" if private else "Galleria"),
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--public", type=Path)
    source.add_argument("--labs-origin", help="Labs base URL including /minimidi/. Authentication headers are read as JSON from stdin.")
    parser.add_argument("--previous", type=Path, help="Discover legacy Labs links in a previous homepage")
    parser.add_argument("--revision", default="HEAD", help="Git revision for page source commit times")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    pages = public_pages(args.public) if args.public else labs_pages(args.labs_origin, json.load(sys.stdin), args.previous)
    if not pages:
        parser.error("No published pages were found")
    args.output.write_text(render(pages, private=bool(args.labs_origin), revision=args.revision), encoding="utf-8")
    print(f"Indexed {len(pages)} pages")
