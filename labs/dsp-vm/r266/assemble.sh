set -eu
D=../
if test -f legacy/src/program.cpp;then D=legacy;fi
(cd "$D"; sha256sum -c --quiet "$OLDPWD/assembler.sha256")
python3 "$D/tools/table.py" out/sine.inc 1 16
g++ -Iout -std=c++20 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -I"$D/include" assemble.cpp "$D/src/program.cpp" -o out/assemble
out/assemble < gate.dsp > out/gate.inc
