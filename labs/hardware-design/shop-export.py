"""Bundle the same filters and artwork for the extracted build archive."""

from pathlib import Path
from subprocess import check_output
import os
from shutil import copyfile

web = Path(__file__).resolve().parents[2] / "configurator/web/hardware-design"
out = Path(os.environ["BENCH_OUT"])
site = "https://nevynit.github.io/miniMIDI-v2"
origin = site + "/configurator/hardware-design/"
(out / "covers").mkdir(exist_ok=True)
for cover in (web / "covers").glob("music-*.webp"):
    copyfile(cover, out / "covers" / cover.name)
html = (web / "shop.html").read_text()
for sheet in ["guide.css", "shop.css"]:
    html = html.replace(
        f'<link rel="stylesheet" href="{sheet}" />',
        f'<style>{(web / sheet).read_text()}</style>',
    )
js = check_output(
    ["esbuild", "shop.mjs", "--bundle", "--platform=browser", "--format=esm",
     "--external:node:*", "--minify"],
    cwd=web, text=True,
)
html = (html.replace('href="/minimidi"', f'href="{site}"')
        .replace('<a href="miniMIDI-Breadboard.zip" download>Offline bundle</a>', '')
        .replace('href="./"', f'href="{origin}"')
        .replace('href="wizard.html"', f'href="{origin}wizard.html"')
        .replace('href="bench.html"', 'href="index.html"')
        .replace('<script type="module" src="shop.mjs"></script>', f'<script type="module">{js}</script>'))
(out / "catalogue.html").write_text(html.replace("https://ai.dweomyr.it/minimidi/", site + "/"))
