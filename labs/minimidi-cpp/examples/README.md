# Trace a click and edit its history

Run these commands from the directory containing LICENSE and include/.
The first command builds the independent Consumer Engineer's D01 example.
The program prints sample values without playing audio. Both readers first see 12000. After the edit, both read −6000 from history.

```sh
g++ -std=c++17 -Iinclude examples/D01/examples.cpp -o click
./click
bash examples/build.sh D01
```

The last command needs Linux, Bash, GCC, Node and an active Emscripten SDK.
It runs the native checks, builds a native listening library and tests the
compiled WebAssembly without opening an audio device. Find the outputs in the
temporary directory printed at startup. Set PREFIX to an absolute installation
prefix to use its include directory.

In D01/listen.cpp, render(delaySteps, edited) returns two consecutive arrays
of 92160 floats each at 48 kHz. Copy both before rendering again. The first
array contains the direct signal. The second contains audio read from history one to four steps
later (120 ms per step). Set edited to 1 to hear the echo an octave higher.
An invalid delay returns a null pointer. Load listen.js as a classic script,
await Module(), then call the instance's _render and read HEAPF32 at the
returned byte offset divided by four.

## Sources and credit

The miniMIDI Contract Design Consumer Engineers wrote the independent examples
and listening clients. The migration changes only contract includes in their
C++ files. Each directory keeps its original stage identifier. See the
[approved snapshots and individual checks](https://github.com/NevynIt/miniMIDI-v2/tree/efa2eee582d8b635b77f6a93da86a6842cfa7fd0/labs/contract-design/web)
and the accompanying MIT license. The D01 playback settings come from
D01/PLAYBACK.md. Application helpers belong to their individual examples.

## Full repository checkout

Run `bash examples/build.sh` for every available stage, or supply stage names
such as D03R D04R. The D01 download contains only the pilot. To create it run
`python3 examples/package.py /tmp/windows.zip`.

D09 uses the repository's Lua 5.4.8 archive and its bundled license
(labs/lua-runtime/vendor). Set LUA_ARCHIVE to an absolute path for another
copy of the same archive. The build needs GNU make and Python 3.
D10 requires GNU objcopy and the x86-64 Linux linker layout. D11 reuses
the build identity checks from D11/CHECKS.md and player.html. Its standalone
WASM and native kernel must match the pinned binaries. Toolchain changes
can fail these checks. Replay used GCC 12.2.0 and Emscripten 3.1.64.
