#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(mktemp -d)
echo "Build directory $out"
flags=(-std=c++17 -Wall -Wextra -Werror -O2 -I"${PREFIX:-$root}/include")
cd "$root/examples"
if (( ! $# )); then set -- D*; fi
for d in "$@"; do
  [[ $d =~ ^D[0-9]{2}R?$ && -f $d/examples.cpp ]]
  echo "$d"
  mkdir "$out/$d"
  (
    cd "$out/$d"
    src="$root/examples/$d"
    native=()
    wasm=()
    case $d in
      D09)
        lua=${LUA_ARCHIVE:-$root/../lua-runtime/vendor/lua-5.4.8.tar.gz}
        echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $lua" | sha256sum -c -
        for target in native wasm; do
          mkdir "$target"
          tar xf "$lua" -C "$target"
        done
        n=native/lua-5.4.8/src
        w=wasm/lua-5.4.8/src
        make -s -C "$n" -j4 MYCFLAGS=-fPIC liblua.a
        emmake make -s -C "$w" -j4 CC=emcc AR="emar rcu" RANLIB=emranlib MYCFLAGS=-Oz liblua.a
        native=(-I"$n" "$n/liblua.a" -lm)
        wasm=(-I"$w" "$w/liblua.a")
        ;;
      D10)
        native=("$src/helper.cpp")
        wasm=("${native[@]}")
        for addr in 0x600000 0x700000; do
          g++ "${flags[@]}" -fno-pie -no-pie -DHELPER_BASE=$addr \
            -Wl,--section-start=.pulse=$addr,--section-start=.voice=$(printf "0x%x" $((addr+64))),--section-start=.meter=$(printf "0x%x" $((addr+4096))) \
            "$src/examples.cpp" "${native[@]}" -o check
          objcopy -O binary --only-section=.pulse --only-section=.voice check pulse.bin
          objcopy -O binary --only-section=.meter check meter.bin
          ./check
        done
        ;;
      D11)
        g++ "${flags[@]}" -fPIC -shared "$src/kernel.cpp" -o kernel.so
        python3 "$root/examples/identity.py"
        native=(-I. -I"$src" ./kernel.so)
        wasm=("$src/kernel.cpp")
        ;;
    esac
    if [[ $d != D10 ]]; then
      g++ "${flags[@]}" "$src/examples.cpp" "${native[@]}" -o check
      ./check
    fi
    g++ "${flags[@]}" -shared -fPIC "$src/listen.cpp" "${native[@]}" -o listen.so
    exports=_render
    case $d in
      D04R|D05|D06) exports+=,_outcome ;;
      D07) exports+=,_outcome,_readyAt ;;
      D08) exports+=,_outcome,_stepAt ;;
      D09) exports+=,_countTurns,_selected ;;
      D10) exports+=,_maskAt ;;
      D11) exports+=,_digest,_accent,_diagnose ;;
      D12) exports+=,_misses ;;
    esac
    if [[ $d == D11 ]]; then
      em++ "${flags[@]}" -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS="$exports" \
        "$src/listen.cpp" "${wasm[@]}" -o listen.wasm
      node "$root/examples/kernel.cjs"
      exit 0
    fi
    em++ "${flags[@]}" -UNDEBUG "$src/listen.cpp" "${wasm[@]}" --no-entry \
      -sMODULARIZE -sSINGLE_FILE -sENVIRONMENT=web,node -sEXPORTED_FUNCTIONS="$exports" -o listen.js
    node "$root/examples/check.cjs" "$d"
  )
done
