# Private copies in the build tree. Keep the shared TinyUSB checkout and
# the stock Pico builds unchanged. Match the pinned host revision exactly.
function(apc_host_source file sha original replacement)
  set(path "${PICO_TINYUSB_PATH}/src/${file}")
  file(SHA256 "${path}" digest)
  if(NOT digest STREQUAL sha)
    message(FATAL_ERROR "Use the pinned TinyUSB dae3f9a3 checkout for ${file}")
  endif()
  get_filename_component(folder "${path}" DIRECTORY)
  get_filename_component(name "${path}" NAME)
  file(READ "${path}" input)
  string(REPLACE "${original}" "${replacement}" patched "${input}")
  if(patched STREQUAL input)
    message(FATAL_ERROR "Unexpected ${file}")
  endif()
  set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}")
  file(WRITE "${output}" "${patched}")
  get_target_property(sources tinyusb_host_base INTERFACE_SOURCES)
  list(FILTER sources EXCLUDE REGEX "/${name}$")
  set_property(TARGET tinyusb_host_base PROPERTY INTERFACE_SOURCES "${sources}")
  target_sources(tinyusb_host_base INTERFACE "${output}")
  target_include_directories(tinyusb_host_base INTERFACE "${folder}")
endfunction()

# R50/R110 and R163. VIA hubs expect the hub descriptor type in wValue.
apc_host_source(host/hub.c 36b4fdf26f819a7882e0d9e76c5189ae3819ca5cb600ad902e27b5aa4a2f74cd
  "HUB_REQUEST_GET_DESCRIPTOR,\n    .wValue   = 0,"
  "HUB_REQUEST_GET_DESCRIPTOR,\n    .wValue   = 0x2900,")
# A full-speed ISO OUT transaction always uses DATA0. Leave PID handling
# for control, interrupt and MIDI bulk transfers in the original driver.
apc_host_source(portable/raspberrypi/rp2040/rp2040_usb.c ec7230e1d4b3c2cba1f0ad5986cae1e63647b456de3e02dd5df7b0a2e5b593af
  "  if (ep->next_pid) {"
  "  if (ep->transfer_type == TUSB_XFER_ISOCHRONOUS) ep->next_pid = 0;\n  if (ep->next_pid) {")
