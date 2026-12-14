#!/usr/bin/env python3
"""Read only PICOBOOT CMD_STATUS from the already-identified, fresh M5 YD ROM."""
import argparse
import ctypes as c
import json
import re
import struct
import sys

U8, U16, I, P = c.c_uint8, c.c_uint16, c.c_int, c.c_void_p
BYTEP = c.POINTER(U8)


class DeviceDescriptor(c.Structure):
    _fields_ = [
        ("length", U8), ("type", U8), ("usb", U16),
        ("cls", U8), ("sub", U8), ("proto", U8), ("ep0", U8),
        ("vid", U16), ("pid", U16), ("release", U16),
        ("manufacturer", U8), ("product", U8), ("serial", U8), ("configs", U8),
    ]


def usb_api():
    lib = c.CDLL("libusb-1.0.so.0")
    signatures = {
        "init": (I, c.POINTER(P)),
        "exit": (None, P),
        "get_device_list": (c.c_ssize_t, P, c.POINTER(c.POINTER(P))),
        "free_device_list": (None, c.POINTER(P), I),
        "get_bus_number": (U8, P),
        "get_device_address": (U8, P),
        "get_port_numbers": (I, P, BYTEP, I),
        "get_device_descriptor": (I, P, c.POINTER(DeviceDescriptor)),
        "open": (I, P, c.POINTER(P)),
        "close": (None, P),
        "get_string_descriptor_ascii": (I, P, U8, BYTEP, I),
        "claim_interface": (I, P, I),
        "release_interface": (I, P, I),
        "control_transfer": (I, P, U8, U8, U16, U16, BYTEP, U16, c.c_uint),
        "error_name": (c.c_char_p, I),
    }
    for name, (restype, *args) in signatures.items():
        fn = getattr(lib, "libusb_" + name)
        fn.restype, fn.argtypes = restype, args
    return lib


def decode_fresh_idle(data):
    if len(data) != 16:
        raise ValueError(f"short/invalid CMD_STATUS: {len(data)} bytes")
    token, code, command, in_progress = struct.unpack_from("<IIBB", data)
    if (token, code, command, in_progress) != (0, 0, 0, 0):
        raise ValueError(f"not fresh and idle: token={token} status={code} cmd={command} busy={in_progress}")
    return {"token": token, "status": code, "command": command, "in_progress": in_progress,
            "status_hex": data.hex()}


def read_status(address, serial, interface):
    lib = usb_api()

    def check(rc, where):
        if rc < 0:
            raise OSError(f"{where}: {lib.libusb_error_name(rc).decode()}")
        return rc

    context = P()
    check(lib.libusb_init(c.byref(context)), "libusb init")
    devices = c.POINTER(P)()
    try:
        n = check(lib.libusb_get_device_list(context, c.byref(devices)), "USB list")
        matches = []
        for i in range(n):
            dev = devices[i]
            if lib.libusb_get_bus_number(dev) != 3 or lib.libusb_get_device_address(dev) != address:
                continue
            ports = (U8 * 8)()
            if lib.libusb_get_port_numbers(dev, ports, len(ports)) == 1 and ports[0] == 1:
                matches.append(dev)
        if len(matches) != 1:
            raise ValueError("expected exactly one device at checked bus/address on physical port 3-1")
        desc = DeviceDescriptor()
        check(lib.libusb_get_device_descriptor(matches[0], c.byref(desc)), "device descriptor")
        if (desc.vid, desc.pid, desc.release, desc.configs) != (0x2e8a, 0x0003, 0x0100, 1):
            raise ValueError("does not match the RP2040 ROM device descriptor")
        h = P()
        check(lib.libusb_open(matches[0], c.byref(h)), "open")
        try:
            def string(index):
                data = (U8 * 128)()
                length = check(lib.libusb_get_string_descriptor_ascii(h, index, data, len(data)), "string descriptor")
                return bytes(data[:length]).decode("ascii")

            if string(desc.product) != "RP2 Boot" or string(desc.serial) != serial:
                raise ValueError("ROM product or iSerial disagrees with independently observed tuple")

            # Claim for the one status request, never detach/reset/reconfigure.
            check(lib.libusb_claim_interface(h, interface), "claim checked PICOBOOT interface")
            try:
                status = (U8 * 16)()
                n = check(lib.libusb_control_transfer(h, 0xC1, 0x42, 0, interface,
                                                       status, len(status), 1000), "PICOBOOT CMD_STATUS IN")
                result = decode_fresh_idle(bytes(status[:n]))
            finally:
                check(lib.libusb_release_interface(h, interface), "release checked interface")
            return result
        finally:
            lib.libusb_close(h)
    finally:
        if devices:
            lib.libusb_free_device_list(devices, 1)
        lib.libusb_exit(context)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--address", type=int, required=True, help="fresh bus-3 address from sysfs/descriptors")
    parser.add_argument("--serial", required=True, help="freshly observed ROM iSerial, not app iSerial")
    parser.add_argument("--interface", type=int, choices=[0, 1], required=True,
                        help="independently checked PICOBOOT interface: helper=0, physical dual-interface=1")
    args = parser.parse_args()
    if not (1 <= args.address <= 127 and re.fullmatch(r"[0-9A-F]{12}", args.serial)):
        parser.error("require a valid device address and the independently observed 12-hex ROM iSerial")
    try:
        data = read_status(args.address, args.serial, args.interface)
    except (OSError, ValueError) as error:
        print(f"T016 STOP: {error}", file=sys.stderr)
        return 1
    print(json.dumps({"result": "fresh_idle", "port": "3-1", "bus": 3, "address": args.address,
                      "serial": args.serial, "interface": args.interface, **data}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
