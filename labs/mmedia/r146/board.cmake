set(f "${SD}/labs/object-store/r138")
target_sources(mm_usb PRIVATE "${R146}/board.cpp" "${R146}/bus.cpp"
    "${SD}/sd.c" "${SD}/ff.c" "${SD}/ffunicode.c" "${f}/disk.cpp")
target_include_directories(mm_usb PRIVATE "${R146}" "${SD}" "${f}" "${f}/pi"
    "${SD}/labs/mmedia" "${SD}/labs/mmedia/r142" "${SD}/labs/mmedia/r134" "${SD}/labs/dsp-vm"
    "${SD}/labs/stack-boot/r137")
target_compile_definitions(mm_usb PRIVATE R14 R134_SMALL R12_PAGES=32)
set_source_files_properties("${R146}/board.cpp" "${R146}/bus.cpp" "${SD}/ff.c" "${f}/disk.cpp"
   PROPERTIES COMPILE_OPTIONS -Os)
target_link_libraries(mm_usb hardware_spi hardware_pio hardware_dma hardware_i2c pico_i2c_slave)
pico_generate_pio_header(mm_usb "${R146}/link.pio")
pico_generate_pio_header(mm_usb "${SD}/../labs/audio-buffers/r120/r9.pio")
target_sources(mm_usb PRIVATE "${R146}/panel.cpp" "${R146}/host.cpp")
target_include_directories(mm_usb PRIVATE ../r96)
target_link_libraries(mm_usb tinyusb_host tinyusb_pico_pio_usb)
set_source_files_properties("${R146}/host.cpp" "${R146}/panel.cpp" PROPERTIES COMPILE_OPTIONS -Os)
