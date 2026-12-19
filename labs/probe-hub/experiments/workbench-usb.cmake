# TinyUSB 0.21.0, native RP2040 host in the silent fixture only. Do not patch
# the SDK, the measurement binaries, the probe or the PIO USB controller.
get_target_property(host_sources tinyusb_host_base INTERFACE_SOURCES)
list(FILTER host_sources EXCLUDE REGEX "/(hcd_rp2040|usbh).c$")
set_property(TARGET tinyusb_host_base PROPERTY INTERFACE_SOURCES "${host_sources}")
set(port "${PICO_TINYUSB_PATH}/src/portable/raspberrypi/rp2040")
set(host "${PICO_TINYUSB_PATH}/src/host")
target_include_directories(hub_program PRIVATE "${port}" "${host}")
file(READ "${port}/hcd_rp2040.c" hcd)
# A SETUP may complete with a stale, armed zero-length status buffer from
# the previous failed transaction. On the bench this was EPX=0x7400 before
# GET_STATUS for hub port 4. Retire only that buffer, under the driver's
# critical section in the idle EPX branch. Keep TinyUSB's active-buffer trap.
set(mark "epx_ctrl_prepare(ep->transfer_type);")
set(fix [=[
      if (tu_edpt_number(ep_addr) == 0 && *buf_reg == 0x7400u &&
          !(usb_hw->sie_ctrl & (USB_SIE_CTRL_START_TRANS_BITS | USB_SIE_CTRL_STOP_TRANS_BITS))) {
        static volatile uint32_t idle_status_reclaims;
        *buf_reg = 0;
        busy_wait_at_least_cycles(12);
        ++idle_status_reclaims;
      }
]=])
string(REPLACE "${mark}\n      rp2usb_xfer_start" "${mark}\n${fix}      rp2usb_xfer_start" hcd "${hcd}")
if(NOT hcd MATCHES "idle_status_reclaims")
  message(FATAL_ERROR "Unexpected native USB driver")
endif()
# The light fixture needs the configuration, never the optional strings.
# Warm mounts sometimes stopped between these two descriptors on the APC.
file(READ "${host}/usbh.c" usbh)
set(callback "tuh_enum_descriptor_device_cb(daddr, desc_device); // callback")
set(apc [=[
      if (desc_device->idVendor == 0x09e8 && desc_device->idProduct == 0x004e) {
        TU_ASSERT(tuh_descriptor_get_configuration(daddr, 0, _usbh_epbuf.ctrl, 9,
                                                    process_enumeration, ENUM_GET_FULL_CONFIG_DESC),);
        break;
      }
]=])
string(REPLACE "${callback}" "${callback}\n${apc}" usbh "${usbh}")
if(NOT usbh MATCHES "0x09e8")
  message(FATAL_ERROR "Unexpected native USB enumeration")
endif()
# Retry descriptor reads and SET_ADDRESS on the same downstream port. Keep the
# upstream failure path for all other transfers and for exhausted retries.
set(attach "static void enum_new_device(hcd_event_t *event) {")
set(failed "    enum_full_complete(false); // failed to enum")
string(REPLACE "${attach}" "#include \"workbench-enum.h\"\n${attach}\n  port_restarts = 0;" usbh "${usbh}")
string(REPLACE "${failed}" "    if (workbench_retry_discovery(xfer)) return;\n${failed}" usbh "${usbh}")
if(NOT usbh MATCHES "workbench_retry_discovery" OR NOT usbh MATCHES "port_restarts = 0")
  message(FATAL_ERROR "Unexpected native USB address handling")
endif()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/workbench-hcd.c" "${hcd}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/workbench-usbh.c" "${usbh}")
target_sources(hub_program PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/workbench-hcd.c"
                                   "${CMAKE_CURRENT_BINARY_DIR}/workbench-usbh.c")
