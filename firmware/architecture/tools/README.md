# Documentation checks

[Architecture overview](../README.md) · [Evidence and validation](../07-evidence-and-validation.md)

These tools validate the documentation and educational HTML models only. They do not build, load or test firmware, access devices, use microphones or emit audio.

## Local links and examples

From `firmware/architecture/`, using Python 3.10 or later:

```sh
python3 tools/check_docs.py
python3 tools/check_docs.py --self-test
```

The standard-library-only checker verifies local file links and anchors, triple-backtick fence balance, JSON syntax, and the illustrative section/allocation/address arithmetic. External URL availability and Mermaid rendering are deliberately outside its scope. It implements the Markdown features used in this bundle, not a universal Markdown parser.

## Interactive HTML

Install Playwright in an appropriate Python environment and install Chromium, or use an available system `chromium` executable:

```sh
python3 -m pip install playwright
python3 -m playwright install chromium
python3 tools/test_explorer.py
python3 tools/test_explorer.py --screenshots /tmp/minimidi-architecture-screens
```

The browser suite loads the local HTML bytes into Chromium and rejects any HTTP(S) request. It exercises all eight views; memory overflow reporting; ring marker retention and recycling for 8/16/32 blocks; direct/context address binding; invalid address input; synthetic stream underflow and sufficient read-ahead; deployment readiness; and Crossing footprint arithmetic. It checks for horizontal overflow at widths 1365, 390 and 320 pixels and fails on JavaScript errors.

The explorer has no external script, font or image dependency. Its documentation links assume the surrounding directory is available; a downloaded repository preserves them. Opening HTML inside GitHub's normal file viewer will show source, not run the models.

No screenshot is itself evidence of MCU timing, actual source-module relocation, hardware correctness or a production storage implementation.

The Timing view exercises synthetic per-core admission, one RR turn, PB overrun deferral and deadline faults. The JSON checker also checks illustrative per-core cycle budgets. These are arithmetic/documentation tests, not physical timing qualification.
