target_sources(mm_usb PRIVATE ../dsp-vm/src/native.cpp)
target_compile_definitions(mm_usb PRIVATE DSP_FIXED=1 DSP_PRECISION=16 DSP_PHASE_BITS=32 DSP_CORE_ONLY=1)
target_include_directories(mm_usb PRIVATE ../dsp-vm/include)
pico_set_binary_type(mm_usb copy_to_ram)
