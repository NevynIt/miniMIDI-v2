option(MM1_USB_DEVICE_NATIVE "Use RP2040 TinyUSB backend instead of the host fake" OFF)
option(MM1_USB_DEVICE_TEST "Build the Device component conformance executable on host" ON)

if(MM1_USB_DEVICE_NATIVE)
    if(NOT TARGET tinyusb_device OR NOT TARGET pico_unique_id)
        message(FATAL_ERROR "Initialize the pinned Pico SDK before adding USB Device")
    endif()
    if(NOT DEFINED MM1_USB_PRODUCT OR NOT DEFINED MM1_USB_BCD_DEVICE)
        message(FATAL_ERROR "The native Device requires MM1_USB_PRODUCT and MM1_USB_BCD_DEVICE")
    endif()
    string(LENGTH "${MM1_USB_PRODUCT}" mm1_product_length)
    if(mm1_product_length LESS 1 OR mm1_product_length GREATER 63 OR
       NOT MM1_USB_PRODUCT MATCHES "^[A-Za-z0-9 ._+()-]+$")
        message(FATAL_ERROR "MM1_USB_PRODUCT must be a nonempty ASCII product label (max 63)")
    endif()
    set(MM1_USB_VID 0xCAFE CACHE STRING "Slice 1 development USB VID")
    set(MM1_USB_PID 0x4009 CACHE STRING "Slice 1 development USB PID")
    foreach(field IN ITEMS MM1_USB_VID MM1_USB_PID MM1_USB_BCD_DEVICE)
        if(NOT "${${field}}" MATCHES "^0[xX][0-9a-fA-F][0-9a-fA-F]?[0-9a-fA-F]?[0-9a-fA-F]?$")
            message(FATAL_ERROR "${field} must be a 16-bit hexadecimal literal")
        endif()
    endforeach()
    # Pico's TinyUSB target exports sources. Use the same config/include path
    # for them and our descriptor/pump without compiling two stack copies.
    add_library(mm1_usb_device INTERFACE)
    target_sources(mm1_usb_device INTERFACE
        "${CMAKE_CURRENT_LIST_DIR}/device.c"
        "${CMAKE_CURRENT_LIST_DIR}/backend_tinyusb.c"
        "${CMAKE_CURRENT_LIST_DIR}/usb_descriptors.c")
    target_include_directories(mm1_usb_device INTERFACE
        "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/../../contracts")
    target_compile_features(mm1_usb_device INTERFACE c_std_11)
    target_compile_definitions(mm1_usb_device INTERFACE MM1_DEVICE_USE_NATIVE=1
        "MM1_USB_PRODUCT=\"${MM1_USB_PRODUCT}\""
        "MM1_USB_VID=${MM1_USB_VID}" "MM1_USB_PID=${MM1_USB_PID}"
        "MM1_USB_BCD_DEVICE=${MM1_USB_BCD_DEVICE}")
    target_link_libraries(mm1_usb_device INTERFACE pico_stdlib pico_unique_id tinyusb_device)
else()
    add_library(mm1_usb_device STATIC device.c backend_fake.c)
    target_include_directories(mm1_usb_device PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/../../contracts")
    target_compile_features(mm1_usb_device PUBLIC c_std_11)
    if(MM1_USB_DEVICE_TEST)
        add_executable(mm1_usb_device_test test_device.c)
        target_link_libraries(mm1_usb_device_test PRIVATE mm1_usb_device)
        add_test(NAME mm1_usb_device_component COMMAND mm1_usb_device_test)
    endif()
endif()
