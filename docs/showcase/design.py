"""Export the standalone design workbenches and Circuit player to Pages."""

from pathlib import Path
import posixpath
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
EXTENSIONS = {
    ".bin", ".cpp", ".css", ".csv", ".elf", ".gz", ".hpp", ".html",
    ".js", ".json", ".md", ".mjs", ".pcm", ".sf2", ".svg", ".txt", ".uf2",
    ".wasm", ".webp", ".xlsx", ".yaml", ".zip",
}



def copy_tracked(source, destination, excluded=()):
    """Copy the reviewed web tree, resolving its in-tree HTML aliases."""
    names = subprocess.check_output(
        ["git", "-C", ROOT, "ls-files", "-z", "--", source]
    ).decode().split("\0")
    prefix = source + "/"
    for name in filter(None, names):
        relative = name.removeprefix(prefix)
        name_path = Path(relative)
        # Web Tracks ships its licensed, synthetic starter pack, stored with the app.
        starter = source == "configurator/web" and (
            (relative.startswith("hardware-design/webtracks/pack/")
             and name_path.suffix in {".ncs", ".syx", ".wav"})
            or relative == "hardware-design/webtracks/data/Empty.ncs"
        )
        permitted = name_path.suffix in EXTENSIONS or name_path.name in {"LICENSE", "LICENSES"}
        if relative.startswith(excluded) or not (starter or permitted):
            continue
        path = (ROOT / name).resolve(strict=True)
        if not path.is_relative_to(ROOT / source):
            raise ValueError(f"{name} points outside the public web tree")
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)


def export(out):
    design = out / "configurator"
    copy_tracked("configurator/web", design, excluded=("review/",))
    standard = out / "apc-emulator/standard"
    copy_tracked("labs/apc-emulator/web/standard", standard)

    transfer = design / "hardware-design/transfer.mjs"
    original = transfer.read_text()
    declaration, rest = original.split("\n\n", 1)
    if not declaration.startswith("export const standard"):
        raise ValueError("Unexpected designer transfer URL")
    transfer.write_text(
        "export const standard = new URL('../../apc-emulator/standard/', import.meta.url)\n\n" + rest
    )

    # Rebase cross-workbench navigation to the gallery root at any hosting prefix.
    for directory in (design, standard):
        for file in directory.rglob("*.html"):
            parent = file.relative_to(out).parent
            file.write_text(re.sub(
                r'href="/minimidi/([^"]+)"',
                lambda match: f'href="{posixpath.relpath(match[1], parent)}"',
                file.read_text(),
            ))

    for file in ("boards.csv", "catalogue.mjs"):
        page = design / "hardware-design" / file
        page.write_text(page.read_text().replace(
            "/minimidi/apc-emulator/standard/inventory.html",
            "../../apc-emulator/standard/inventory.html",
        ))

    workshop = standard / "designer/workshop.js"
    workshop.write_text(workshop.read_text().replace(
        "/minimidi/configurator/hardware-design/board.html",
        "../../configurator/hardware-design/board.html",
    ))

    # The public Board Live page doubles as the download page for these examples.
    examples_source = ROOT / "labs/hardware-design/ws34641"
    examples_out = design / "hardware-design/ws34641"
    examples_out.mkdir(exist_ok=True)
    for name in ("WS34641-Live", "WS34641-Steps"):
        shutil.copyfile(examples_source / f"{name}.yaml", examples_out / f"{name}.yaml")
        shutil.copyfile(examples_source / "artifacts" / f"{name}.uf2", examples_out / f"{name}.uf2")
    shutil.copyfile(examples_source / "THIRD-PARTY.txt", examples_out / "THIRD-PARTY.txt")
    board = design / "hardware-design/board.html"
    downloads = """    <details id="examples" open>
      <summary>Waveshare RP2350-USB-C 34641 downloads</summary>
      <p>Download a ready-to-flash UF2 for this board, or open the editable YAML project in Firmware Designer.</p>
      <ul>
        <li>Live · <a href="ws34641/WS34641-Live.uf2" download>UF2</a> · <a href="ws34641/WS34641-Live.yaml" download>project YAML</a></li>
        <li>Steps · <a href="ws34641/WS34641-Steps.uf2" download>UF2</a> · <a href="ws34641/WS34641-Steps.yaml" download>project YAML</a></li>
      </ul>
      <p><a href="https://github.com/NevynIt/miniMIDI-v2/tree/main/labs/hardware-design/ws34641">Setup and source</a> ·
        <a href="ws34641/THIRD-PARTY.txt">Third-party notices</a></p>
    </details>
"""
    html = board.read_text()
    if "  </main>" not in html:
        raise ValueError("Board Live is missing its main section")
    board.write_text(html.replace("  </main>", downloads + "  </main>", 1))

    # The listening room uses the listener's own Pack or its original built-in demo.
    circuit = out / "circuit-tracks"
    copy_tracked("labs/usb-descriptors/r198/site", circuit)
    page = circuit / "index.html"
    page.write_text(page.read_text().replace("../studio/Studio.html", "../crossing-1.5/")
                    .replace("Full Studio on Labs", "Full Studio").replace("on Labs. The", "in the gallery. The"))
    exchange = circuit / "exchange.html"
    if not (out / "virtual-rig/r191/index.html").is_file():
        exchange.write_text(exchange.read_text().replace(
            "../virtual-rig/r191/",
            "https://github.com/NevynIt/miniMIDI-v2/tree/main/labs/virtual-rig/r191",
        ))


if __name__ == "__main__":
    export(Path(sys.argv[1]))
