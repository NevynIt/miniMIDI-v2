import time, struct, threading, traceback
from concurrent.futures import ThreadPoolExecutor
from bench import r
import usb.core, usb.util


def arrival(deadline, prev):
    path = r.SYS / "5-1"
    while time.monotonic() < deadline:
        try:
            if (path / "idProduct").read_text().strip() == "4276" and (
                path / "serial"
            ).read_text().strip() == "A1257247063E2178":
                addr = int((path / "devnum").read_text())
                if addr != prev:
                    dev = usb.core.find(
                        bus=5, address=addr, idVendor=0xCAFE, idProduct=0x4276
                    )
                    if (
                        dev is not None
                        and dev.serial_number == "A1257247063E2178"
                        and dev.product == "R276 SRAM"
                    ):
                        return dev
        except (OSError, ValueError, usb.core.USBError):
            pass
        time.sleep(0.025)
    raise RuntimeError("No verified R276 arrival")


def load(dev, duration):
    cfg = dev.get_active_configuration()
    endpoints = [
        [i.bInterfaceNumber, i.bInterfaceClass, [e.bEndpointAddress for e in i]]
        for i in cfg
    ]
    print("Interfaces", endpoints, flush=True)
    assert endpoints == [
        [0, 2, [129]],
        [1, 10, [2, 130]],
        [2, 8, [3, 131]],
        [3, 1, []],
        [4, 1, [4, 132]],
    ]
    for i in [0, 1, 2, 3, 4]:
        if dev.is_kernel_driver_active(i):
            dev.detach_kernel_driver(i)
        usb.util.claim_interface(dev, i)
    dev.ctrl_transfer(0x21, 0x22, 3, 0, None, timeout=400)
    start = time.monotonic_ns()

    def lane(ep):
        times = []
        failure = None
        seq = 0
        zlp = 0
        try:
            while (
                time.monotonic_ns() - start < duration * 1e9
                and not (r.R / "FIRMWARE-STOP").exists()
            ):
                if ep == 2:
                    msg = bytes((seq + i) & 255 for i in range(64))
                elif ep == 4:
                    msg = bytes(
                        v
                        for i in range(16)
                        for v in (
                            (i % 4) * 16 + 9,
                            144 + (i // 4),
                            (seq + i) % 128,
                            64 + i,
                        )
                    )
                else:
                    lba = 1 + (seq % 120)
                    cdb = struct.pack(">BBIBHB", 40, 0, lba, 0, 4, 0)
                    msg = struct.pack(
                        "<4sIIBBB16s", b"USBC", seq, 2048, 128, 0, 10, cdb
                    )
                before = time.monotonic_ns()
                assert dev.write(ep, msg, 500) == len(msg)
                if ep == 3:
                    data = bytes(dev.read(131, 2048, 500))
                    status = bytes(dev.read(131, 13, 500))
                    assert status == struct.pack(
                        "<4sIIB", b"USBS", seq, 0, 0
                    ), status.hex()
                    assert data == b"".join(
                        bytes([j ^ 90]) * 512 for j in range(lba, lba + 4)
                    )
                else:
                    got = bytearray()
                    while len(got) < 64:
                        packet = dev.read(ep + 128, 64, 500)
                        if not len(packet):
                            zlp += 1
                            assert ep == 2 and zlp <= seq
                            continue
                        got.extend(packet)
                    assert got == msg, (got.hex(), msg.hex())
                times.append((before - start, time.monotonic_ns() - before))
                seq += 1
                if ep != 3:
                    time.sleep(0.001)
        except Exception:
            failure = traceback.format_exc()
        print(ep, seq, failure, flush=True)
        return dict(ep=ep, times=times, error=failure, zlp=zlp)

    with ThreadPoolExecutor(3) as pool:
        return dict(
            address=dev.address,
            interfaces=endpoints,
            start=start,
            streams=list(pool.map(lane, [2, 3, 4])),
        )


def session(start, stop, results):
    # Fresh libusb context for each new address in the container.
    import subprocess, json, sys

    for wait in (1.9, 11.9):
        if stop.wait(max(0, start + wait - time.monotonic())):
            return
        if (r.R / "FIRMWARE-STOP").exists():
            return
        try:
            proc = subprocess.run(
                [sys.executable, "-B", __file__],
                timeout=7,
                capture_output=True,
                text=True,
            )
            print(proc.stderr, flush=True)
            proc.check_returncode()
            result = json.loads(proc.stdout)
            results.append(result)
            if any(x["error"] for x in result["streams"]):
                return
        except Exception:
            results.append(dict(error=traceback.format_exc()))
            print(results[-1], flush=True)
            break


if __name__ == "__main__":
    import sys, json, contextlib
    from bench import guard

    guard()
    with contextlib.redirect_stdout(sys.stderr):
        dev = arrival(time.monotonic() + 0.7, None)
        try:
            result = load(dev, 4.8)
        finally:
            usb.util.dispose_resources(dev)
    print(json.dumps(result))
