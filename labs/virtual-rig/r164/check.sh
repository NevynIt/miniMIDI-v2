#!/usr/bin/env bash
source flags.sh
bash compile.sh
sha256sum --quiet -c results/baseline.sha256
for chunk in 1 32 127 256 480;do
 (cd build; ./check ../reference/Crossing.mmp "$chunk")
 sha256sum --quiet -c results/baseline.sha256
done
if [ "${1:-}" = native ];then exit;fi
bash cross.sh wasm
node wasm.cjs
node bridge.cjs
build/check build/Return.mmp
python3 inspect_project.py
if [ "${1:-}" = web ];then exit;fi
for target in m0 m33;do
 bash cross.sh "$target"
 arm-none-eabi-size -A "build/$target.elf" |grep -E '^\.(data|bss|media) '
 python3 -B arm.py "$target"
done
