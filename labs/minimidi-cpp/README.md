# miniMIDI for C++17

Layer a kick and a clap at the same instant. The starter adds 24000 and
12000 to one sample, advances by 32 frames and reads the peak back from
the previous block. You should see 32767, the largest signed 16-bit value.
The starter prints the result in your terminal. It never opens an audio device.

If you extracted miniMIDI.tar.gz, skip to **Run the installed starter**.
Use the extracted miniMIDI directory as the prefix. Keep the headers and
CMake configuration together.

## Build from source

Use CMake 3.16 or later and a C++17 compiler. From the library source directory,
run these commands in a POSIX shell with a single-configuration generator.

```sh
cmake -S . -B build
cmake --install build --prefix "$PWD/prefix"
cmake --build build --target package
```

The last command creates `build/miniMIDI.tar.gz`. To use the archive on
another machine, extract it and use the extracted `miniMIDI` directory as
the prefix below.

## Run the installed starter

In a POSIX shell run `ls` to check that you see the extracted miniMIDI
directory or your installed prefix. If CMake cannot locate the package,
check for lib/cmake/miniMIDI/miniMIDIConfig.cmake under that prefix and
repeat configuration with the corrected path. If your build tool puts
first_block in a configuration folder, run it from there. Keep edits
outside the extraction directory before unpacking another copy.

```sh
prefix="$PWD/miniMIDI"  # Use "$PWD/prefix" for the source install above.
cmake -S "$prefix/share/miniMIDI/starter" -B first -DCMAKE_PREFIX_PATH="$prefix"
cmake --build first
./first/first_block
```

Expect `Previous block, first sample = 32767`. Open `main.cpp` in the installed starter directory. Try changing 12000 to 6000 and the expected value in the final check to 30000. Repeat the last two commands to see the unclipped sum. Copy the starter directory
to begin your own project. For an existing CMake target named `instrument`,
add these lines after creating the target.

```cmake
find_package(miniMIDI CONFIG REQUIRED)
target_link_libraries(instrument PRIVATE miniMIDI::miniMIDI)
```

Include `<minimidi/windows.hpp>` for audio blocks and history, or
`<minimidi/minimidi.hpp>` for all twelve headers. The library is header-only.

## Source and verification

The headers come from miniMIDI Contract Design, copyright 2026 NevynIt.
See [LICENSE](LICENSE) for the MIT terms. [provenance.json](provenance.json)
maps each installed name to its approved final revision, review round,
Git commit, repository path and original SHA-256 digest. The import
changes dependency include paths. The maintained Windows header also includes documentation comments and formatting changes. The executable C++ is unchanged.

In a Git checkout with the original commits available, run
`python3 tests/check.py` to compare the imports and test both packages.
