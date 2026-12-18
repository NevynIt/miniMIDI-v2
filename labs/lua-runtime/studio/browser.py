from pathlib import Path
from playwright.sync_api import sync_playwright

folder = Path(__file__).parent
source = (folder / "show.lua").read_text().strip()
fragment = (folder / "page.html").read_text()
mock = """<script>
window.commands=[];
window.Ensemble={
status:null,onStatus(f){window.update=f},onLine(f){window.output=f},
async lua(x){commands.push(["lua",x])},
async script(x){commands.push(["script",x])},
async send(x){commands.push(["send",x]);return "OK"},
register(n,s,r){window.save=s;window.restore=r}
}
</script>"""
with sync_playwright() as p:
    browser = p.chromium.launch(args=["--no-sandbox"])
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.set_content(mock + '<div id="lua">' + fragment + "</div>")

    def field(name):
        return page.locator(f'[data-t="{name}"]')

    assert not errors, errors
    assert field("run").is_disabled()
    assert field("code").input_value().strip() == source
    page.evaluate(
        "update({duet:[0,1,1,2,20720],seq:[1,1,99,19,0,0,0,2],routes:[1,2],buses:[1,45,2,40]})"
    )
    assert "Bar 2" in field("position").inner_text()
    assert "20720" in field("meter").inner_text()
    for width in [1280, 350]:
        page.set_viewport_size({"width": width, "height": 800})
        assert page.evaluate("document.documentElement.scrollWidth") <= width
    for name in ["run", "preset", "unscript"]:
        field(name).click()
    field("cmd").fill("eval print(42)")
    field("cmd").press("Enter")
    page.evaluate("output('42')")
    assert field("out").inner_text().strip().endswith("42")
    calls = page.evaluate("commands")
    assert calls[0][0] == "script" and calls[0][1].strip() == source
    assert calls[1:] == [
        ["send", "show 4"],
        ["send", "unscript"],
        ["lua", "eval print(42)"],
    ]
    for bad in ["x" * 1537, "🐚", " "]:
        field("code").fill(bad)
        assert field("run").is_disabled()
    page.evaluate("restore({source:'print(1)'})")
    assert page.evaluate("save().source") == "print(1)"
    field("reset").click()
    assert field("code").input_value().strip() == source
    page.evaluate("update(null)")
    assert field("run").is_disabled()
    assert not errors, errors
    browser.close()
    print("Studio browser passed")
