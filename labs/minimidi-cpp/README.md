# miniMIDI for C++17

The starter mixes two signals into the first sample of an audio block.
It advances the track by one block and reads the first sample of the previous block from history.
The sum of 24,000 and 12,000 exceeds the range of a signed 16-bit sample,
so the mixer limits it to 32,767. The program prints the result without
opening an audio device.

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

```sh
prefix="$PWD/prefix"
cmake -S "$prefix/share/miniMIDI/starter" -B first -DCMAKE_PREFIX_PATH="$prefix"
cmake --build first
./first/first_block
```

Expect `Previous block, first sample = 32767`. Copy the starter directory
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
