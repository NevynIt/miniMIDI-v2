# C++ documentation pilot

From labs/minimidi-cpp run

```sh
source /tmp/minimidi-cpp/env
python3 documentation/build_site.py
node tests/site.cjs
git diff --check -- . ':!web/demo/windows.js' ':!web/emscripten-license.txt'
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

The generator requires complete Windows documentation and compiles and
runs documentation/windows.cpp with assertions enabled. Keep its five
step markers synchronized with documentation/windows.py. The four class
pages use the same comments as the header inventory. Run tests/check.py
to compare the maintained code with the pinned imports. Windows glossary
locators point to the unchanged D01 snapshot so documentation edits cannot
invalidate the original line numbers.

## Refreshing downloads and the Windows demo

From the library root with Emscripten 3.1.64 available, run

```sh
source /opt/emsdk/emsdk_env.sh
cmake -S . -B .work/pkg
cmake --build .work/pkg --target package
cp .work/pkg/miniMIDI.tar.gz web/
cp include/minimidi/windows.hpp web/include/minimidi/
bash examples/windows-demo/build.sh web/demo
cp /opt/emsdk/upstream/emscripten/LICENSE web/emscripten-license.txt
python3 documentation/build_site.py
node tests/site.cjs
/opt/browser-venv/bin/python examples/windows-demo/verify.py web/demo
```

The ./demo/ entry uses a single-file loader with embedded WASM.
Keep its assets relative and retain the Labs link. The browser test checks
the simulated mount and enables a shared local file origin for download
checks in an isolated Chromium process. The generated loader and upstream
license retain their original whitespace.

## Assemble a guide without mixing it with the reference

Read [the author's page map](guides/AUTHOR.md). Edit the lesson in
guides/play.md. Keep its page keys, the starter's two headings in order,
the code fences and the five step keys. guides/render.py escapes the
programs and links named concepts only in prose. Review the first mention
in context before extending its word lists. The same spelling can mean a
musical track or a C++ object. Use the glossary entry for that particular
meaning. Keep author exercises and checks outside web/.

For example, the Track story first lets the reader run a program that
prints 8000. The number 1 means an offset in edit and a destination in
advance. Explain that difference before discussing the ring size. Put
the exact range beside each method in the reference. Never infer the
method's return text from the story. Both generated views call fields
with one declaration. The class page shows a member's fields directly
below its signature. The API index links to each overload separately.

After rebuilding packages and the demo, run these checks as well as the
site and demo tests above. Use the same tool environment.

```sh
python3 documentation/guides/check.py
python3 documentation/test_api.py
python3 documentation/api.py .work/model.json --enforce minimidi/windows.hpp
python3 tests/ownership.py .work/model.json
bash documentation/glossary/replay.sh
```

Check the rendered page from a direct link as well as from search.
Compare the first screen at phone width with desktop. Look for an action
the reader can take without knowing the implementation. A passing code
check cannot tell you if the instructions are behind a menu or a button
covers the last line. The browser test compares the displayed program
text with the fences and lesson source, checks each class member against
its API article and downloads each file into a fresh browser context.
