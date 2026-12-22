#!/usr/bin/env bash
source flags.sh
if [ "$1" = wasm ];then
 ${EMXX:-/opt/emsdk/upstream/emscripten/em++} "${flags[@]}" -Os "${src[@]}" reference/replay.cpp --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=8388608 \
 -sEXPORTED_FUNCTIONS=_start,_input,_output,_result,_sizeOut,_footprint,_audio,_trace,_rows,_checks,_change,_maximum -o build/check.wasm
else
 cpu=cortex-m0plus
 if [ "$1" = m33 ];then cpu=cortex-m33;fi
 b=build/$1
 arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft "${flags[@]}" -Os -ffunction-sections -fdata-sections -DARM "${src[@]}" reference/replay.cpp \
  -nostartfiles -Tbare.ld --specs=nano.specs --specs=nosys.specs \
  -Wl,--gc-sections,-u,footprint,-u,trace,-u,rows,-u,audio,-u,input,-u,output,-u,sizeOut,-u,maximum,-u,checks,-Map,"$b.map" -o "$b.elf"
 arm-none-eabi-size "$b.elf"
 arm-none-eabi-objcopy -O binary "$b.elf" "$b.bin"
fi
if [ "$1" = wasm ];then
 ${EMXX:-/opt/emsdk/upstream/emscripten/em++} "${flags[@]}" -Os "${src[@]}" reference/bridge.cpp --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=2097152 \
 -sEXPORTED_FUNCTIONS=_staging,_message,_openProject,_exportProject,_connectPort,_disconnectPort,_midi,_selectSound,_command,_state,_positionOf,_paint,_renderBlock -o build/player.wasm
fi
