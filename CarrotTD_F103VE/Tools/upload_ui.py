#!/usr/bin/env python3
"""
Upload Tools/CarrotTD_UI.bin to the WildFire STM32F103VE onboard W25Q64 Flash
at W25Q64_UI_BASE (0x00580000, relative offset 0x00180000 from 0x00400000)
over USART1 (default auto-detected CH340, 115200 8N1) using pure Win32 ctypes.
Preserves existing W25Q64 BGM pack at 0x00400000.
"""

import argparse
import os
import struct
import sys
import time
import zlib

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)
import upload_bgm as ubgm  # Reuse verified WinSerial, CH340 auto-detect & error map

DEFAULT_BIN = os.path.join(SCRIPT_DIR, "CarrotTD_UI.bin")
UI_REL_OFFSET = 0x00180000
UI_MAX_SIZE = 0x00270000


def main():
    parser = argparse.ArgumentParser(description="Upload CarrotTD UI pack to W25Q64 via USART1")
    parser.add_argument("--port", default=None, help="Serial port (default: auto-detect CH340)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--bin", dest="bin_path", default=DEFAULT_BIN, help="Path to CarrotTD_UI.bin")
    args = parser.parse_args()

    port = args.port
    if not port:
        port = ubgm.auto_detect_ch340_port()
        if not port:
            avail = ubgm.list_serial_ports()
            raise RuntimeError(
                f"Could not auto-detect CH340 serial port. Available ports: {avail}. "
                f"Please pass --port COMx explicitly."
            )
        print(f"Auto-detected CH340 port: {port}")

    if not os.path.isfile(args.bin_path):
        raise FileNotFoundError(f"UI pack not found: {args.bin_path}")

    with open(args.bin_path, "rb") as f:
        data = f.read()

    if len(data) < 256 or data[:4] != b"UI01":
        raise ValueError("Invalid CarrotTD_UI.bin magic header (expected UI01)")
    if len(data) > UI_MAX_SIZE:
        raise ValueError(f"UI pack too large: {len(data)} > {UI_MAX_SIZE}")

    total = len(data)
    print(f"Loaded {args.bin_path}: {total} bytes ({total / 1024.0:.2f} KB)")
    print(f"Target W25Q64 offset: rel=0x{UI_REL_OFFSET:06X} (abs=0x{0x00400000 + UI_REL_OFFSET:06X})")
    print(f"Opening {port} @ {args.baud} bps...")

    ser = ubgm.WinSerial(port, args.baud, timeout_ms=100)
    try:
        print("Waiting for board uploader handshake (sending CBGM_WR!)...")
        rx_acc = b""
        deadline = time.monotonic() + 15.0
        ready = False
        while time.monotonic() < deadline:
            ser.write(ubgm.MAGIC_TRIGGER)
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
                "No READY response from board. Ensure updated firmware is flashed "
                "and no serial monitor is holding the port."
            )

        print("Board entered uploader mode! Erasing W25Q64 UI partition (BGM preserved)...")
        ser.purge()
        ser.set_timeout(200)
        ser.write(ubgm.SYNC_PREFIX + b"E" + struct.pack("<II", UI_REL_OFFSET, total))
        ack = ser.read_until_byte(30.0)
        if ack != b"K":
            raise RuntimeError(f"Erase failed or timed out (ack={ack!r})")

        print(f"Uploading {total / 1024.0:.1f} KB in {ubgm.CHUNK_SIZE}-byte verified chunks...")
        t_start = time.monotonic()
        off = 0
        retries_total = 0

        while off < total:
            block = data[off:off + ubgm.CHUNK_SIZE]
            crc = zlib.crc32(block) & 0xFFFFFFFF
            rel_addr = UI_REL_OFFSET + off
            pkt = ubgm.SYNC_PREFIX + b"W" + struct.pack("<IHI", rel_addr, len(block), crc) + block

            ok = False
            last_err = ""
            for attempt in range(5):
                ser.write(pkt)
                ack = ser.read_until_byte(5.0)
                if ack == b"K":
                    ok = True
                    break
                retries_total += 1
                last_err = ubgm.ERR_CODE_MAP.get(ack, f"unexpected_{ack!r}")
                sys.stdout.write(f"\n  [retry {attempt + 1}/5 @ 0x{rel_addr:06X}: {last_err}]\n")
                sys.stdout.flush()
                ser.purge()
                time.sleep(0.08)

            if not ok:
                raise RuntimeError(
                    f"Chunk write failed at rel=0x{rel_addr:06X} after 5 retries (last error: {last_err})"
                )

            off += len(block)
            elapsed = max(0.001, time.monotonic() - t_start)
            rate_kb = (off / 1024.0) / elapsed
            pct = (off * 100.0) / total
            eta = (total - off) / max(1.0, off / elapsed)
            sys.stdout.write(
                f"\r  [{pct:5.1f}%] {off / 1024.0:6.1f}/{total / 1024.0:6.1f} KB  "
                f"{rate_kb:5.2f} KB/s  ETA {eta:4.0f}s  retries={retries_total}"
            )
            sys.stdout.flush()

        print("\nVerifying full UI pack CRC32 in W25Q64...")
        ser.write(ubgm.SYNC_PREFIX + b"U")
        vfy_acc = b""
        deadline = time.monotonic() + 15.0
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
            raise RuntimeError(f"UI verification failed (response={vfy_acc!r})")

        total_time = time.monotonic() - t_start
        print(f"SUCCESS! UI pack uploaded & verified in {total_time:.1f}s. Board is rebooting!")
    finally:
        ser.close()


if __name__ == "__main__":
    main()
