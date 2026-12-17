from pathlib import Path
from playwright.sync_api import sync_playwright
import re, json

errors = []


def fit(p):
    assert p.evaluate("document.documentElement.scrollWidth <= innerWidth+1")
    assert p.evaluate("""[...document.querySelectorAll('button,select')].every(e=>{
        if(e.offsetWidth===0)return true;let r=e.getBoundingClientRect();
        return r.left>=-1&&r.right<=innerWidth+1
    })""")


def ss(p, name):
    p.wait_for_timeout(175)
    fit(p)
    p.screenshot(path="build/" + name + ".png", full_page=True)


with sync_playwright() as pw:
    browser = pw.chromium.launch(
        args=["--no-sandbox", "--autoplay-policy=no-user-gesture-required"]
    )

    def page(w, h):
        p = browser.new_page(viewport=dict(width=w, height=h), accept_downloads=True)
        p.set_default_timeout(4000)
        p.on("pageerror", lambda e: errors.append(str(e)))
        p.add_init_script("""window.rms=0;
        const old=AudioBuffer.prototype.copyToChannel;
        AudioBuffer.prototype.copyToChannel=function(data,...args){
           window.rms=Math.max(window.rms,data.reduce((s,v)=>s+v*v,0)/data.length);
           return old.call(this,data,...args);
        }""")
        p.goto(Path("dist/index.html").resolve().as_uri())
        p.wait_for_selector("body[data-ready]")
        return p

    p = page(1360, 820)

    def click(i):
        p.locator("#" + i).click()

    def tab(i):
        p.locator("[data-page=" + i + "]").click()

    def port(i):
        p.locator('[data-port="' + str(i) + '"]').click()

    def wait(i, s):
        p.wait_for_function(
            "([id,s])=>document.getElementById(id).textContent.includes(s)", arg=[i, s]
        )

    def command(s):
        p.fill("#command", s)
        p.press("#command", "Enter")

    def download(i):
        with p.expect_download() as item:
            click(i)
        return Path(item.value.path()).read_bytes()

    def upload(i, name, b):
        with p.expect_file_chooser() as picker:
            click(i)
        picker.value.set_files(
            dict(name=name, mimeType="application/octet-stream", buffer=b)
        )

    ss(p, "studio")
    click("guide")
    wait("dialogTitle", "Quick guide")
    p.keyboard.press("Escape")
    click("credits")
    wait("dialogTitle", "Credits")
    p.keyboard.press("Escape")
    click("listen")
    wait("listen", "Audio on")
    click("run")
    wait("log", "Orbit installed")
    p.wait_for_function("window.rms>.00001")
    wait("state", "dormant")
    assert p.inner_text("#heap") == "0 B"
    p.select_option("#patch", "lowpass")
    wait("parameterLabel", "Cutoff")
    p.focus("#amount")
    p.keyboard.press("ArrowRight")
    wait("parameterValue", "1251")
    p.focus("#gain")
    p.keyboard.press("ArrowLeft")
    wait("gainValue", "44%")
    ss(p, "playing")
    click("scopeMode")
    wait("scopeTitle", "Live output")
    click("panic")
    wait("voices", "0 / 8")
    p.locator('[data-note="60"]').hover()
    p.mouse.down()
    wait("voices", "1 / 8")
    p.mouse.up()
    wait("voices", "0 / 8")
    p.keyboard.down("d")
    wait("voices", "1 / 8")
    p.keyboard.up("d")
    wait("voices", "0 / 8")
    click("listen")
    click("scopeMode")
    for n in range(3):
        port(n)
        click("shell")
        command(f"x={n + 10}")
        command("?x")
        wait("log", str(10 + n))
        p.press("#command", "ArrowUp")
        assert p.input_value("#command") == "?x"
        p.fill("#command", "")
    port(1)
    command("while true do end")
    click("interrupt")
    wait("state", "Lua active")
    port(2)
    command("?x")
    wait("log", "12")
    click("shell")
    port(0)
    click("shell")
    wait("state", "Lua dormant")
    click("clear")
    assert p.inner_text("#log") == ""
    p.fill("#code", "bad syntax !!!")
    p.press("#code", "Control+Enter")
    wait("log", "ERR")
    p.select_option("#example", "/flash/sweep.lua")
    p.select_option("#mode", "3")
    click("run")
    tab("trace")
    wait("jobs", "Background")
    p.locator("#jobs button").first.click()
    wait("state", "Lua dormant")
    click("stress")
    wait("traceStatus", "stopped")
    wait("heap", "0 B")
    ss(p, "trace")
    click("atlas")
    wait("traceStatus", "UART 1")
    assert p.inner_text("#heap") != "0 B"
    p.wait_for_function(
        "document.getElementById('traceStatus').textContent.includes('stopped')",
        timeout=11000,
    )
    wait("traceStatus", "0 errors")
    wait("heap", "0 B")
    assert len(json.loads(p.input_value("#events"))) == 17
    tab("studio")
    wait("pattern", "32 steps")
    assert p.input_value("#patch") == "echo"
    wait("listen", "Audio on")
    click("listen")
    tab("trace")
    click("record")
    tab("studio")
    p.select_option("#mode", "2")
    p.fill("#code", 'print("take 1")')
    click("run")
    wait("log", "take 1")
    tab("trace")
    click("record")
    trace = download("exportTrace")
    assert "take 1" in str(trace)
    upload("importTrace", "trace.json", trace)
    wait("traceStatus", "Loaded")
    p.fill("#events", p.input_value("#events").replace("take 1", "take 2"))
    click("replay")
    wait("traceStatus", "stopped")
    tab("studio")
    wait("log", "take 2")
    click("saveScript")
    p.fill("#dialogBody input", "/sd/boot.lua")
    p.locator("#actions .primary").click()
    assert download("download") == b'print("take 1")'
    tab("library")
    click("boot")
    wait("log", "boot applied")
    tab("library")
    click("saveCfg")
    image = download("exportCfg")
    assert image.startswith(b"MML1")
    upload("importCfg", "bad.mml", b"abc")
    wait("fileStatus", "rejected")
    upload("importCfg", "good.mml", image)
    wait("fileStatus", "Installed")
    click("loadCfg")
    wait("fileStatus", "Recalled")
    upload("importLua", "good.lua", b"print(12)")
    p.locator("#actions .primary").click()
    wait("files", "good.lua")
    ss(p, "library")
    p.locator("#files div").filter(has_text="good.lua").get_by_text("Delete").click()
    p.locator("#actions .primary").click()
    wait("fileStatus", "Deleted")
    click("root")
    p.locator("#files button").filter(has_text="flash").click()
    wait("files", "packet.lua")
    p.fill("#filter", "synth.note")
    p.locator("#bindings button").first.click()
    assert p.input_value("#command") == "mm.synth.note()"
    p.fill("#command", "")
    click("shell")
    p.select_option("#example", "/flash/wire.lua")
    click("run")
    wait("log", "sent")
    port(2)
    wait("prompt", "hex")
    wait("log", "a5 01 ba")
    command("ff 00")
    port(0)
    click("run")
    wait("log", "ff00")
    port(2)
    click("shell")
    wait("portStatus", "Native")
    tab("binary")
    click("pack")
    wait("decoded", "Packed")
    assert download("rawDownload") == bytes.fromhex("02773c5c4358")
    click("unpack")
    wait("decoded", "key = 60")
    ss(p, "binary")
    p.fill("#readSchema", "be:H")
    p.locator("#byteGrid button").nth(1).click()
    click("unpack")
    wait("decoded", "30524")
    p.fill("#schema", "B")
    p.fill("#values", "{255}")
    click("overwrite")
    wait("decoded", "Packed")
    assert p.input_value("#hex").startswith("02 ff")
    p.fill("#hex", "0g")
    click("unpack")
    wait("decoded", "hex digits")
    upload("rawImport", "test.bin", b"\x02")
    click("unpack")
    wait("decoded", "ERR")
    p.select_option("#codecDemo", label="Float inspection")
    click("unpack")
    wait("decoded", "gain = 0.5")
    p.close()
    for w, h in [(390, 844), (1280, 720), (884, 720)]:
        p = page(w, h)
        ss(p, "studio-" + str(w))
        click("run")
        wait("log", "Orbit installed")
        for k in ["binary", "library", "trace"]:
            tab(k)
            ss(p, k + "-" + str(w))
        p.close()
    browser.close()
    assert not errors, errors
    print("Offline browser workflows passed, 4 layouts and nonzero audio")
