"""Exercise the fragment with a recording transport and the actual Fixed16 host build."""

from pathlib import Path
import subprocess as sp
from playwright.sync_api import sync_playwright

fragment = Path("ensemble/page.html").read_text()
mock = """<script>
window.lines=[]; window.Ensemble={
status:null, onStatus(cb){window.update=cb},onLine(cb){window.output=cb},
async lua(line){lines.push(line)},async send(line){lines.push('!'+line)}
}</script>"""
with sync_playwright() as pw:
    b = pw.chromium.launch(args=["--no-sandbox"])
    for width in [1280, 350]:
        p = b.new_page(viewport={"width": width, "height": 860})
        errors = []
        p.on("pageerror", lambda e: errors.append(str(e)))
        p.set_content(mock + '<div id="lua">' + fragment + "</div>")

        def field(k):
            return p.locator('[data-t="' + k + '"]')

        assert field("run").is_disabled()
        assert (
            field("code").input_value().strip()
            == Path("ensemble/show.lua").read_text().strip()
        )
        p.evaluate("update({duet:[0,1,1,2,13000,40000]})")
        assert "13000" in field("meter").inner_text()
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")
        field("run").click()
        for i in range(field("pick").locator("option").count()):
            field("pick").select_option(index=i)
            field("try").click()
        field("open").click()
        field("cmd").fill("?x")
        field("cmd").press("Enter")
        field("exit").click()
        field("stop").click()
        p.evaluate('output("Tide ended")')
        assert "Tide ended" in field("out").inner_text()
        field("code").fill("x" * 763)
        assert field("run").is_disabled()
        field("reset").click()
        assert field("run").is_enabled()
        p.evaluate("update(null)")
        assert field("run").is_disabled()
        lines = p.evaluate("lines")
        assert lines[-4:] == ["lua", "?x", "exit", "!quiet"]
        assert all(
            0 < len(s) <= 767 and all(32 <= ord(c) <= 126 for c in s) for s in lines
        )
        assert not errors, errors
        print(width, "px, score bytes", len(lines[0]))
        p.close()
    b.close()
for line in lines[:-4]:
    sp.run(["build-tide/render", line], check=True)
sp.run(["build-tide/render"], check=True)
