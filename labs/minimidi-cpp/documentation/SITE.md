# C++ documentation pilot

From labs/minimidi-cpp run

```sh
source /tmp/minimidi-cpp/env
python3 documentation/build_site.py
node tests/site.cjs
git diff --check
```

Use the [API dependencies](API.md), C++17 compiler and Node Playwright
with Chromium. The generator runs the glossary and registry checks, reads
the L03 inventory directly and writes web/index.html. Edit layout.html,
build_site.py, web/site.css and web/site.js as appropriate. Regenerate after
changing any content. Keep the existing web directory intact. The generator
checks downloaded headers, starter sources, license and provenance against
the maintained inputs. Refresh the individual files and CMake package before
building the site after library edits.

The existing 8114 service serves web/ at its root. The host mounts it at
/minimidi/cpp/. Use relative paths for files. The brand returns to /minimidi.
After integration check the host mount, Labs return, archive, individual
headers and search. The browser test maps that mount to checkout files
inside Chromium. It does not publish or start a server.

Link to #start, #headers, #api, #glossary, #research, #downloads or #credits.
The generator encodes declaration IDs as fragments and prefixes source IDs
with ref-. Use the permanent links on entries. Use term('audio-block', 'audio block')
for the first relevant prose mention in a section. Choose an explicit glossary
ID for each sense. Leave code and existing links alone. Search includes aliases
and all senses. With previews off, links go directly to the full entry.

L09 owns Windows coverage enforcement. Keep Clang records even when XML
is absent. Review missing fields and the unmatched XML count before enabling
the header gate described in API.md. L07 leaves the gate off.

## Integrating the Windows demo

Place the compiled entry at web/demo/index.html with its scripts, WASM and
other assets under web/demo/. Resolve those assets relative to the demo.
Include the keyboard-accessible miniMIDI brand link to /minimidi and a
return to ../#playground. Regenerate the site to replace the pending notice
with ./demo/. Register demo IDs and validate the catalog in tests/glossary.py
before populating glossary demos. Add runtime credits and notices before
redistributing dependencies. Replay the browser checks and verify WASM
loading through the host mount after integration.
