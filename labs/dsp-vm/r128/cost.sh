#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r128/prepare.sh
source r128/flags.sh
echo "insert,text_B,data_B,bss_B" >build-r128/arm.csv
opts=()
for label in dry active; do
    if [[ $label == active ]]; then opts+=(-DAPC_REED_COLOUR); fi
    arm-none-eabi-g++ -mcpu=cortex-m33 -march=armv8-m.main+fp+dsp -mthumb -mfloat-abi=softfp -mcmse \
        -O3 -ffunction-sections -fdata-sections -fstack-usage "${flags[@]}" "${opts[@]}" \
        -c r128/cost.cpp -o "build-r128/$label.o"
    arm-none-eabi-size "build-r128/$label.o" | awk -v mode="$label" 'NR==2 {print mode "," $1 "," $2 "," $3}' >>build-r128/arm.csv
done
cat build-r128/arm.csv
