"""Exercise three real OS streams without touching the hardware bench."""

import os, select, subprocess, time, tty

p = subprocess.Popen(
    ["build/console", "--pty"],
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    stderr=subprocess.PIPE,
    bufsize=0,
)
ports = []


def receive(fd, expected):
    end = time.monotonic() + 2
    data = b""
    while expected not in data and time.monotonic() < end:
        if select.select([fd], [], [], 0.1)[0]:
            data += os.read(fd, 4096)
    assert expected in data, (data, expected)


try:
    for _ in range(2):
        path = p.stderr.readline().split()[1]
        fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
        tty.setraw(fd)
        ports.append(fd)
    for i, fd in enumerate(ports):
        os.write(fd, b"lua\n")
        receive(fd, b"Lua ready")
        os.write(fd, f"x={i + 20};print('port',x)\n".encode())
        receive(fd, f"port\t{i + 20}\n".encode())
    # Leave UART 1 unread during a large print job on that port.
    os.write(ports[1], b"for i=1,2000 do print(string.rep('p',120)) end\n")
    time.sleep(0.02)
    p.stdin.write(b"eval print('live USB')\n")
    receive(p.stdout.fileno(), b"live USB\n")
    while select.select([ports[1]], [], [], 0.01)[0]:
        os.read(ports[1], 4096)
    p.stdin.write(b"uart 1 binary\n")
    receive(p.stdout.fileno(), b"ok\n")
    os.write(ports[1], b"\x00\xff\x11")
    time.sleep(0.04)
    os.write(ports[0], b"mm.uart.write(1, mm.uart.read(1):reverse())\n")
    receive(ports[1], b"\x11\xff\x00")
    print("Three streams and binary UART exchange passed")
finally:
    p.terminate()
    p.wait(timeout=2)
    for fd in ports:
        os.close(fd)
