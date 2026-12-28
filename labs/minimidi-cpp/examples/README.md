# Change a click after recording it

Save a click, then change the sound an echo would play.
Run the click example to see which value each reader gets. It prints
numbers in your terminal and leaves your speakers silent.

## Follow one sample

From the directory containing LICENSE and include/, use a C++17 compiler.

```sh
g++ -std=c++17 -Iinclude examples/D01/examples.cpp -o /tmp/click
/tmp/click
```

Look for `click 12000 history -6000 -6000 range rejected 1`.

1. In `examples/D01/examples.cpp`, the track starts at block 6. A block
   contains 32 samples of one channel. The program writes 12000 to sample
   11 of block 8, two blocks ahead.
2. At block 8, both readers get 12000. The program saves a copy of that
   number. That copy is the click you see in the output.
3. At block 9, the program reaches back one block and changes the sample
   to −6000. Both readers look back and see the new number. The saved
   copy still holds 12000.

The final 1 means both out-of-range requests failed as expected. Eight
storage slots give this track five past blocks, one current block and
two future blocks. An offset of −6 or +3 reaches outside that span.

The demo ZIP contains source. Extract it in an empty folder. If your download includes `examples/windows-demo/README.md`, open it to
build the audible player. Its separate silent inspector lets you try
the same edit on sample 0. The smaller source package includes the
melody code and command-line checks without the browser controls.

## Check the echo without speakers

On Linux with Bash, GCC, Node and Emscripten 3.1.64 active, run
`bash examples/build.sh D01`. Look for `D01 WASM render passed`.
The script runs the native example, builds a native audio library and
checks the WebAssembly output in Node. It prints the temporary output
directory first. To use installed headers, set PREFIX to the absolute
path of the directory containing include/.

To use the resulting D01/listen.js in your own page, load it as a classic
script. In an async function, request a three-step echo one octave higher.

```js
const player = await Module();
const address = player._render(3, 1);
if (!address) throw new RangeError("Choose one to four steps.");
const first = address / 4;
const samples = player.HEAPF32.slice(first, first + 2 * 92160);
```

The first argument counts steps of 120 milliseconds. The second selects
the octave change. Use 0 for the original pitch. Check for a null result
before reading memory. The address counts bytes, so divide by four to
index the array of four-byte floats. The first 92,160 values hold the
original sound at 48,000 frames per second. The next 92,160 hold the
echo. Copy both with slice before another call reuses the storage.

## Build other examples from the repository

Run `bash examples/build.sh D03R D04R` to choose two examples or omit
the names to build all available examples. To share the small click
and melody package, run `python3 examples/package.py /tmp/windows.zip`.

- D09 needs GNU make, Python 3 and the Lua 5.4.8 archive under
  labs/lua-runtime/vendor. Keep the Lua license with the archive.
  Set LUA_ARCHIVE to an absolute path to use another copy.
- D10 uses GNU objcopy and the x86-64 Linux linker layout.
- D11 checks the native kernel and WebAssembly against the approved
  builds in D11/CHECKS.md and player.html. If the identities differ,
  check your tools. The original run used GCC 12.2.0 and Emscripten 3.1.64.

The miniMIDI Contract Design Consumer Engineers wrote the independent
examples and audio programs. The migration changed only the contract
includes in their C++ files. Each example keeps its own application
helpers and original directory name. See the accompanying MIT license
and the [original examples and checks](https://github.com/NevynIt/miniMIDI-v2/tree/efa2eee582d8b635b77f6a93da86a6842cfa7fd0/labs/contract-design/web),
including D01/PLAYBACK.md for the listening settings.
