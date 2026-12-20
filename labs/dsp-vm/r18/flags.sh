b=build-r18
usb=../usb-descriptors
vm=$usb/ensemble/dsp-vm
flags=(-I$b -Ir18 -I$vm/include -I$vm/include/dsp -I$usb/src -I$usb/studio -I$usb/ensemble
  -std=c++20 -ffp-contract=off -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16
  -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DMM_STUDIO=1 -DMM_DUET=1)
sources=($vm/src/{program,native,vm}.cpp $b/rack.cpp r18/live.cpp)
