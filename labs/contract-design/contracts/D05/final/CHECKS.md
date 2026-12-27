# D05 · Verification

Compared contract.hpp and examples.cpp byte for byte with 9415cceb8a933ab47547b7fe53e781862e72c3ff v2. Both matched. Compared sibling final headers against Git blobs before compilation.

- D01 52edc411c59def4a91b763007897953d77e2560d
- D04 cbd4b3b67ae3bc0db20ff60829594bb924eb77c0
- D02 1a80c02b69613bf41a805a4de5fdd9778e3bf30b

All four commands in [README](README.md#checks-and-limits) passed with C++17 and warnings as errors on GCC 12.2, Clang 14 and Arm GNU 12.2.1 for Cortex-M0+ and M33. These check declarations and assertions only. Hardware, SRAM, timing and cross-target behavior remain open for validation. See [replay scope](DECISIONS.md) for V04, V07 and V08.

[Publication](https://ai.dweomyr.it/minimidi/apc-emulator/contracts/D05/) staged with index.html and contract.hpp only. Both matched HTTP bytes at localhost port 8103 under /contracts/D05/. Chromium at 320, 390 and 1280 CSS pixels passed offline and served width checks with exact embedded sources. Served sibling links responded and the relative header download matched at all widths. Symbol click and keyboard activation targeted /minimidi with destination intercepted. Authenticated gateway untested. Coordinator owns index update.

## SHA-256

    84cd54b812a583280b3091cb018ec74c35e004de8652f422a4d5f1503ae22dd2  index.html
    dff0b8ac0d73b899a4f923e98158169bca040ce9cfb07b58212f2473cbd82d05  contract.hpp
    9d151e13bcd5b7be26a781ad01436aac1aa00f1f4bf605173fc43943c86f61e9  examples.cpp
