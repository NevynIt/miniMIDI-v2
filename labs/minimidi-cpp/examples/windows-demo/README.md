# Shape an echo

From the source root, activate Emscripten 3.1.64 and run
`bash examples/windows-demo/build.sh /tmp/site/demo` with Bash and Python 3.
Open the resulting index.html directly or copy the output to the static
site's demo/ directory. The Labs link targets the authenticated /minimidi
index. All playback code runs locally. No server or network is required.

Use Tab and Enter to reach and start playback. Arrow keys change delay
and volume. Space toggles checkboxes. Pause holds your place. Stop returns
to the beginning. Reset all restores both examples and stops playback.
The bars show the root mean square (RMS) level of each signal before mixing, one bar per step in the 16-step loop.
The loop uses the original Consumer Engineer D01/listen.cpp unchanged
from the named-header migration. The separate lab.cpp inspector uses the
click and edit values from D01/examples.cpp. The four-step delay limit belongs to
the melody, while the inspector tests Track's own offset bounds.

For automated checks install Python Playwright and its Chromium browser.
Run `python3 examples/windows-demo/verify.py /tmp/site/demo`.
