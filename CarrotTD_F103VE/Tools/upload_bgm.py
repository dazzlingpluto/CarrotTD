#!/usr/bin/env python3
"""
Upload Tools/CarrotTD_BGM.bin to the WildFire STM32F103VE onboard W25Q64 Flash
over USART1 (default COM6, 115200 8N1) using pure Win32 ctypes (no pyserial).
"""

import argparse
import ctypes
from ctypes import wintypes, byref, c_uint32
import os
import re
import struct
import subprocess
import sys
import time
import winreg
import zlib

DEFAULT_BIN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "CarrotTD_BGM.bin")
MAGIC_TRIGGER = b"CBGM_WR!"
SYNC_PREFIX = b"\xAA\x55"
CHUNK_SIZE = 2048

ERR_CODE_MAP = {
    b"1": "hdr_timeout",
    b"2": "bad_range",
    b"3": "data_timeout",
    b"4": "crc_mismatch",
    b"5": "flash_verify_fail",
    b"R": "generic_retry",
    b"":  "ack_timeout",
}

GENERIC_READ = 0x80000000
GENERIC_WRITE = 0x40000000
OPEN_EXISTING = 3
INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value
PURGE_RXCLEAR = 0x0008
PURGE_TXCLEAR = 0x0004


class DCB(ctypes.Structure):
    _fields_ = [
        ("DCBlength", wintypes.DWORD),
        ("BaudRate", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("wReserved", wintypes.WORD),
        ("XonLim", wintypes.WORD),
        ("XoffLim", wintypes.WORD),
        ("ByteSize", ctypes.c_ubyte),
        ("Parity", ctypes.c_ubyte),
        ("StopBits", ctypes.c_ubyte),
        ("XonChar", ctypes.c_char),
        ("XoffChar", ctypes.c_char),
        ("ErrorChar", ctypes.c_char),
        ("EofChar", ctypes.c_char),
        ("EvtChar", ctypes.c_char),
        ("wReserved1", wintypes.WORD),
    ]


class COMMTIMEOUTS(ctypes.Structure):
    _fields_ = [
        ("ReadIntervalTimeout", wintypes.DWORD),
        ("ReadTotalTimeoutMultiplier", wintypes.DWORD),
        ("ReadTotalTimeoutConstant", wintypes.DWORD),
        ("WriteTotalTimeoutMultiplier", wintypes.DWORD),
        ("WriteTotalTimeoutConstant", wintypes.DWORD),
    ]


class WinSerial:
    def __init__(self, port: str, baud: int = 115200, timeout_ms: int = 1000):
        self.k32 = ctypes.windll.kernel32
        self.k32.CreateFileW.restype = wintypes.HANDLE
        dev = port if port.startswith("\\\\.\\") else f"\\\\.\\{port}"
        self.handle = self.k32.CreateFileW(
            dev, GENERIC_READ | GENERIC_WRITE, 0, None, OPEN_EXISTING, 0, None
        )
        if not self.handle or self.handle == INVALID_HANDLE_VALUE:
            err = ctypes.GetLastError()
            raise OSError(f"Failed to open {port} (WinError {err})")

        dcb = DCB()
        dcb.DCBlength = ctypes.sizeof(DCB)
        if not self.k32.GetCommState(self.handle, byref(dcb)):
            self.close()
            raise OSError("GetCommState failed")

        dcb.BaudRate = baud
        dcb.ByteSize = 8
        dcb.Parity = 0      # NOPARITY
        dcb.StopBits = 0    # ONESTOPBIT
        dcb.flags = 0x0001  # fBinary only (no hardware/software flow control)
        if not self.k32.SetCommState(self.handle, byref(dcb)):
            self.close()
            raise OSError("SetCommState failed")

        self.set_timeout(timeout_ms)
        self.k32.PurgeComm(self.handle, PURGE_RXCLEAR | PURGE_TXCLEAR)

    def set_timeout(self, timeout_ms: int):
        to = COMMTIMEOUTS()
        to.ReadIntervalTimeout = 50
        to.ReadTotalTimeoutMultiplier = 0
        to.ReadTotalTimeoutConstant = timeout_ms
        to.WriteTotalTimeoutMultiplier = 0
        to.WriteTotalTimeoutConstant = 5000
        self.k32.SetCommTimeouts(self.handle, byref(to))

    def purge(self):
        self.k32.PurgeComm(self.handle, PURGE_RXCLEAR | PURGE_TXCLEAR)

    def write(self, data: bytes):
        written = c_uint32(0)
        buf = ctypes.create_string_buffer(data, len(data))
        ok = self.k32.WriteFile(self.handle, buf, len(data), byref(written), None)
        if not ok or written.value != len(data):
            raise OSError(f"WriteFile failed (wrote {written.value}/{len(data)})")

    def read(self, n: int) -> bytes:
        buf = ctypes.create_string_buffer(n)
        read_n = c_uint32(0)
        ok = self.k32.ReadFile(self.handle, buf, n, byref(read_n), None)
        if not ok:
            raise OSError("ReadFile failed")
        return buf.raw[:read_n.value]

    def read_until_byte(self, timeout_s: float) -> bytes:
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            b = self.read(1)
            if b:
                return b
        return b""

    def close(self):
        if self.handle and self.handle != INVALID_HANDLE_VALUE:
            self.k32.CloseHandle(self.handle)
            self.handle = None


def list_serial_ports():
    ports = []
    try:
        key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DEVICEMAP\SERIALCOMM")
        i = 0
        while True:
            try:
                _, val, _ = winreg.EnumValue(key, i)
                ports.append(val)
                i += 1
            except OSError:
                break
        winreg.CloseKey(key)
    except OSError:
        pass
    return sorted(ports)


def auto_detect_ch340_port():
    try:
        out = subprocess.check_output(
            [
                "powershell", "-NoProfile", "-Command",
                "Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match 'COM\\d+' } | Select-Object -ExpandProperty Name",
            ],
            text=True,
            timeout=5,
            stderr=subprocess.DEVNULL,
        )
        for line in out.splitlines():
            if "CH340" in line.upper():
                m = re.search(r"(COM\d+)", line)
                if m:
                    return m.group(1)
    except Exception:
        pass
    return None


def main():
    parser = argparse.ArgumentParser(description="Upload CarrotTD BGM pack to W25Q64 via USART1")
    parser.add_argument("--port", default=None, help="Serial port (default: auto-detect CH340)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--bin", dest="bin_path", default=DEFAULT_BIN, help="Path to CarrotTD_BGM.bin")
    args = parser.parse_args()

    port = args.port
    if not port:
        port = auto_detect_ch340_port()
        if not port:
            avail = list_serial_ports()
            raise RuntimeError(
                f"Could not auto-detect CH340 serial port. Available ports: {avail}. "
                f"Please pass --port COMx explicitly."
            )
        print(f"Auto-detected CH340 port: {port}")

    if not os.path.isfile(args.bin_path):
        raise FileNotFoundError(f"BGM pack not found: {args.bin_path}")

    with open(args.bin_path, "rb") as f:
        data = f.read()

    if len(data) < 256 or data[:4] != b"1MGB":
        raise ValueError("Invalid CarrotTD_BGM.bin magic header")

    total = len(data)
    print(f"Loaded {args.bin_path}: {total} bytes ({total / 1024.0:.2f} KB)")
    print(f"Opening {port} @ {args.baud} bps...")

    ser = WinSerial(port, args.baud, timeout_ms=100)
    try:
        print("Waiting for board uploader handshake (sending CBGM_WR!)...")
        rx_acc = b""
        deadline = time.monotonic() + 15.0
        ready = False
        while time.monotonic() < deadline:
            ser.write(MAGIC_TRIGGER)
            time.sleep(0.15)
            chunk = ser.read(256)
            if chunk:
                rx_acc += chunk
                if b"READY" in rx_acc:
                    ready = True
                    break
            time.sleep(0.10)

        if not ready:
            raise TimeoutError(
                "No READY response from board. Ensure the updated firmware is flashed "
                "and no serial monitor is holding the port."
            )

        print("Board entered BGM uploader mode! Erasing W25Q64 upper partition...")
        ser.purge()
        ser.set_timeout(200)
        ser.write(SYNC_PREFIX + b"E" + struct.pack("<II", 0, total))
        ack = ser.read_until_byte(20.0)
        if ack != b"K":
            raise RuntimeError(f"Erase failed or timed out (ack={ack!r})")

        print(f"Uploading {total / 1024.0:.1f} KB in {CHUNK_SIZE}-byte verified chunks...")
        t_start = time.monotonic()
        addr = 0
        retries_total = 0

        while addr < total:
            block = data[addr:addr + CHUNK_SIZE]
            crc = zlib.crc32(block) & 0xFFFFFFFF
            pkt = SYNC_PREFIX + b"W" + struct.pack("<IHI", addr, len(block), crc) + block

            ok = False
            last_err = ""
            for attempt in range(5):
                ser.write(pkt)
                ack = ser.read_until_byte(5.0)
                if ack == b"K":
                    ok = True
                    break
                retries_total += 1
                last_err = ERR_CODE_MAP.get(ack, f"unexpected_{ack!r}")
                sys.stdout.write(
                    f"\n  [retry {attempt + 1}/5 @ 0x{addr:06X}: {last_err}]\n"
                )
                sys.stdout.flush()
                ser.purge()
                time.sleep(0.08)

            if not ok:
                raise RuntimeError(
                    f"Chunk write failed at offset 0x{addr:06X} after 5 retries (last error: {last_err})"
                )

            addr += len(block)
            elapsed = max(0.001, time.monotonic() - t_start)
            rate_kb = (addr / 1024.0) / elapsed
            pct = (addr * 100.0) / total
            eta = (total - addr) / max(1.0, addr / elapsed)
            sys.stdout.write(
                f"\r  [{pct:5.1f}%] {addr / 1024.0:6.1f}/{total / 1024.0:6.1f} KB  "
                f"{rate_kb:5.2f} KB/s  ETA {eta:4.0f}s  retries={retries_total}"
            )
            sys.stdout.flush()

        print("\nVerifying full BGM pack CRC32 in W25Q64...")
        ser.write(SYNC_PREFIX + b"V")
        vfy_acc = b""
        deadline = time.monotonic() + 10.0
        verified = False
        while time.monotonic() < deadline:
            c = ser.read(64)
            if c:
                vfy_acc += c
                if b"OK" in vfy_acc:
                    verified = True
                    break
                if b"ERR" in vfy_acc:
                    break

        if not verified:
            raise RuntimeError(f"Verification failed (response={vfy_acc!r})")

        total_time = time.monotonic() - t_start
        print(f"SUCCESS! BGM uploaded & verified in {total_time:.1f}s. Board is rebooting!")
    finally:
        ser.close()


if __name__ == "__main__":
    main()
