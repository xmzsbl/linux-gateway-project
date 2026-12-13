"""PTY sender restored from the teaching example; C sets raw mode."""
import os
import pty
import time

positive = bytes.fromhex("AA 55 01 03 01 00 01 00 FD 00 F8 E6")
bad_crc = bytes.fromhex("AA 55 01 03 01 00 01 FF CB 00 98 B7")
negative = bytes.fromhex("AA 55 01 03 01 00 01 FF CB 00 98 B6")


def write_all(fd, data):
    offset = 0
    while offset < len(data):
        written = os.write(fd, data[offset:])
        if written <= 0:
            raise RuntimeError("write made no progress")
        offset += written


master_fd, slave_fd = pty.openpty()
try:
    print("PTY slave:", os.ttyname(slave_fd), flush=True)
    input("Start V1 gateway, then press Enter here...")
    write_all(master_fd, positive[:1])
    print("sent: AA", flush=True)
    time.sleep(1)
    remaining = positive[1:] + bad_crc + negative
    write_all(master_fd, remaining)
    print("sent:", remaining.hex(" ").upper(), flush=True)
    input("Sent. Check gateway output, then Enter to close...")
finally:
    os.close(master_fd)
    os.close(slave_fd)
