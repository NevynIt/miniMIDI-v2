# Source from labs/dsp-vm.
b=build-r27
flags=(-I"$b" -Iinclude -Ir05 -Ir27 -std=c++20 -ffp-contract=off -DDSP_CORE_ONLY=1
       -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
       -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1)
sources=(r27/{api,engine}.cpp src/{native,vm,program}.cpp)
