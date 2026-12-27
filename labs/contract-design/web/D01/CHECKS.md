# D01 checks · 27 December 2026

## Reproduce

From the final directory, use GCC 12.2.0 with the adjacent header and standard library only. Both native runs exited zero with the output in README.md.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
c++ -std=c++17 -O2 -fsanitize=undefined -fno-sanitize-recover=all examples.cpp -o checked
./checked
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Os -Wall -Wextra -Werror -c examples.cpp -o client.o
arm-none-eabi-nm -u client.o
```

Arm GCC 12.2.1 produced an object with unresolved memset, printf and __aeabi_unwind_cpp_pr1. No target execution, physical DMA, concurrent publication or deadline qualification.

From the repository root, extract each second review client at the DECISIONS.md pins and repeat independently.

```sh
f=labs/contract-design/contracts/D01
t=$(mktemp -d)
for role in planner runtime; do
  pin=ee0c383d6c1b725245c9488c43dd8877cd625ffb
  if [ "$role" = runtime ]; then pin=6bc89ea7f7e7b4b058481e545b0ddf6bc3b2196d; fi
  git show "$pin:$f/reviews/$role-2/client.cpp" > "$t/client.cpp"
  c++ -std=c++17 -Wall -Wextra -Werror -I"$f/final" "$t/client.cpp" -o "$t/client" && "$t/client"
done
```

Both exited zero. Planner heard 17000 then 32767 at both taps and verified padded −810 and silence on failure. Runtime heard −26000 then −32768 at both taps and confirmed rejection of range, disjoint transfer, premature reuse and stale publication.

## Static publication

[Hosted D01](https://ai.dweomyr.it/minimidi/contracts/D01/) uses the existing authenticated Labs route. Verify the authenticated Contracts route at /minimidi/contracts/D01/. The external gateway redirects unauthenticated visits to sign-in. Browser checks cover the origin only.

```text
199d290a3a7a19b5bced53686505701079083269e05d42e7255b399855207225  contract.hpp
d87839f83c4117c361756a2b7d3092d6ca26d577b727ebbc8d12cf1f855f9938  examples.cpp
```

Chromium at 320, 390 and 1280 CSS pixels showed no page overflow with all sections expanded. Both relative source downloads and the three embedded source documents matched disk. The symbol click and keyboard Enter navigated to /minimidi. The origin served byte-identical HTML, header, example and all three Markdown files. The shared index is maintained separately.
