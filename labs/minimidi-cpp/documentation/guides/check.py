"""Run from the lab root with Python 3. Preview requires Playwright."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import re
import sys
import html

source = Path(__file__).with_name("play.md").read_text()
archive = Path("web/miniMIDI.tar.gz").resolve()
lesson = Path("documentation/windows.cpp").read_text()
with TemporaryDirectory() as tmp:
    root = Path(tmp)
    (root / archive.name).symlink_to(archive)
    (root / "windows.cpp").write_text(lesson)

    def shell(script):
        run(["sh", "-ec", script], cwd=root, check=True)

    setup, tutorial = re.findall(r"```sh\n(.*?)```", source, re.S)
    shell(setup)
    starter = root / "miniMIDI/share/miniMIDI/starter/main.cpp"
    starter.write_text(starter.read_text().replace("12000", "6000").replace("32767", "30000"))
    shell("\n".join(setup.splitlines()[-2:]))
    shell(tutorial)
    programs = re.findall(r"```cpp\n(.*?)```", source, re.S)
    assert len(programs) == 4
    programs.append(programs[0].replace("0, 12000", "1, 12000")
                    .replace("32767", "24000").replace("== 0", "== 12000"))
    for program in programs:
        (root / "hit.cpp").write_text(program)
        shell("clang++ -std=c++17 -Wall -Wextra -Werror -IminiMIDI/include hit.cpp -o hit && ./hit")

    if "--preview" in sys.argv:
        from playwright.sync_api import sync_playwright
        with sync_playwright() as pw:
            browser = pw.chromium.launch()
            page = browser.new_page()
            page.add_style_tag(path="web/site.css")
            for section in re.split("^## ", source, flags=re.M)[1:]:
                key, body = section.split("\n", 1)
                parts = []
                for item in re.split(r"(```.*?```)", body, flags=re.S):
                    if item.startswith("```"):
                        parts.append("<pre>" + html.escape(item.split("\n", 1)[1][:-3]) + "</pre>")
                    else:
                        for para in item.strip().split("\n\n"):
                            tag = "h3" if para.startswith("### ") else "p"
                            value = re.sub(r"`([^`]+)`", r"<code>\1</code>", html.escape(para.removeprefix("### ")))
                            parts.append(f"<{tag}>{value}</{tag}>")
                page.evaluate("(s)=>document.body.innerHTML=s", "<div style='max-width:65ch;margin:auto'>"+"".join(parts)+"</div>")
                for width in (360, 1280):
                    page.set_viewport_size(dict(width=width, height=800))
                    if page.evaluate("document.documentElement.scrollWidth>innerWidth"):
                        print("overflow", key, width)
                print(key, page.inner_text("body")[:48])
            browser.close()
