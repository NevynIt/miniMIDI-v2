b=build-r64
vm=../usb-descriptors/ensemble/dsp-vm
flags=(-I$b -I$b/packer -Ir64 -I$vm/include -std=c++20 -ffp-contract=off -DDSP_CORE_ONLY=1
  -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15
  -DDSP_FM_ROUND=1 -DMM_STUDIO=1 -DMM_DUET=1 -Wall -Wextra)
sources=($vm/src/{program,rack,package}.cpp $b/{native,vm}.cpp)
