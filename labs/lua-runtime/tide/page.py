from pathlib import Path

src = Path("tide/standalone.html").read_text()
script = Path("tide/serial.js").read_text()
page = Path("ensemble/page.html").read_text()
assert Path("ensemble/show.lua").read_text().strip() in page
src = src.replace("<!--PAGE-->", page)
src = src.replace("/*SCRIPT*/", script)
Path("build-tide/START.HTM").write_text(src)
