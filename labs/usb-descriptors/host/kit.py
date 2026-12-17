"""Bundle lab sources, ready images and measured examples. Never include a bench backup."""

from hashlib import sha256
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
ASSETS = [
    "NOTICES.txt",
    "duo.json",
    "six.json",
    "six-studio.json",
    "ports.json",
    "ports-warning.json",
    "engine-keys.uf2",
    "keys.json",
    "engine-reference.uf2",
    "reference.json",
    "engine-rack.uf2",
    "rack.json",
    "interpreted-keys.json",
    "miniMIDI-rp2040-six.uf2",
    "miniMIDI-rp2040-studio.uf2",
    "miniMIDI-rp2040-4x4.uf2",
    "phrase.wav",
    "studio.wav",
    "demo.wav",
    "tones.wav",
    "studio.json",
    "results.json",
    "endurance.jsonl.gz",
]


def bundle():
    files = [
        Path(p)
        for p in (
            ".clang-format",
            ".gitignore",
            "Makefile",
            "README.md",
            "HANDOFF.md",
            "GLOSSARY.md",
            "BRIEF.md",
        )
    ]
    files.extend(Path("artifacts") / p for p in ASSETS)
    for folder in ("dsp-vm", "engine", "firmware", "host", "src", "tests", "web", "docs"):
        for p in sorted((ROOT / folder).rglob("*")):
            if (
                p.is_file()
                and not p.is_symlink()
                and (
                    p.suffix
                    in {
                        ".hpp",
                        ".h",
                        ".cpp",
                        ".inc",
                        ".cmake",
                        ".py",
                        ".md",
                        ".rack",
                        ".dsp",
                        ".json",
                        ".html",
                        ".css",
                        ".js",
                    }
                    or p.name in {"LICENSE", "CMakeLists.txt"}
                )
            ):
                files.append(p.relative_to(ROOT))
    target = ROOT / "artifacts/dsp-vm-pico.zip"
    sums = []
    with ZipFile(target, "w", compression=ZIP_DEFLATED, compresslevel=9) as archive:
        for path in files:
            data = (ROOT / path).read_bytes()
            archive.writestr("dsp-vm-pico/" + str(path), data)
            sums.append(f"{sha256(data).hexdigest()}  {path}\n")
        archive.writestr("dsp-vm-pico/SHA256SUMS", "".join(sums))
        license_file = (
            ROOT / "LICENSE" if (ROOT / "LICENSE").exists() else ROOT.parents[1] / "LICENSE"
        )
        archive.writestr("dsp-vm-pico/LICENSE", license_file.read_bytes())
    print(target, target.stat().st_size, "bytes")


if __name__ == "__main__":
    bundle()
