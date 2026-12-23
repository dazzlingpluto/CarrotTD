#!/usr/bin/env python3
"""
Convert 3 full-length original Carrot Fantasy BGM MP3 tracks into a single
W25Q64-ready binary pack (Tools/CarrotTD_BGM.bin) using 11,025 Hz mono 4-bit
IMA-ADPCM with IEEE CRC32 integrity checks.

Binary layout (little-endian):
  Offset 0x0000 (256 bytes header):
    uint32 magic          = 0x42474D31 ("BGM1")
    uint32 version        = 1
    uint32 sample_rate    = 11025
    uint32 track_count    = 3
    uint32 total_size     = total file size (header + padded track payloads)
    uint32 payload_crc32  = zlib.crc32(data[256:total_size]) & 0xFFFFFFFF
    BgmTrackEntry tracks[8] (each 16 bytes: offset, byte_len, sample_count, gain_q8, flags)
    zero-padded to 256 bytes
  Offset 0x0100+:
    Each track payload starts on a 256-byte boundary; offset is relative to W25Q64_BGM_BASE.
"""

import ctypes
import os
import struct
import sys
import zlib
import numpy as np
from scipy.signal import butter, sosfiltfilt

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)
import gen_sfx_adpcm as adpcm_mod  # Reuse verified MF decoder & IMA-ADPCM encoder

MP3_ROOT = adpcm_mod.MP3_ROOT
OUT_BIN = os.path.join(SCRIPT_DIR, "CarrotTD_BGM.bin")

BGM_PACK_MAGIC = 0x42474D31
BGM_PACK_VERSION = 1
BGM_MAX_TRACKS = 8
SAMPLE_RATE = 11025
HEADER_SIZE = 256
ALIGN_BYTES = 256
FADE_IN_MS = 5
FADE_OUT_MS = 5
NORM_PEAK = 29500.0
MAX_PACK_BYTES = int(3.5 * 1024 * 1024)

# (name, relative_mp3_path, gain_q8, flags)  flags bit 0 = loop
BGM_TRACKS = [
    ("BGM_TRACK_MAIN",   r"01_bgm\01_BGMusic.mp3",    105, 1),
    ("BGM_TRACK_BATTLE", r"01_bgm\02_Whale.mp3",      105, 1),
    ("BGM_TRACK_WIN",    r"01_bgm\03_Accomplish.mp3", 115, 1),
]


def preprocess_bgm(samples: np.ndarray) -> np.ndarray:
    arr = samples.astype(np.float64)

    # Gentle 4th-order Butterworth LPF at 4.2 kHz (same as SFX pipeline)
    sos = butter(4, 4200.0 / (SAMPLE_RATE / 2.0), btype="low", output="sos")
    arr = sosfiltfilt(sos, arr)

    # Peak normalize to ~90% of 32767 (29500)
    peak = float(np.max(np.abs(arr)))
    if peak < 1.0:
        raise RuntimeError("BGM track peak amplitude is zero")
    arr = arr * (NORM_PEAK / peak)

    # 5ms fade-in and fade-out for click-free loop boundaries
    fade_in = min(len(arr) // 2, int(round(SAMPLE_RATE * FADE_IN_MS / 1000.0)))
    fade_out = min(len(arr) // 2, int(round(SAMPLE_RATE * FADE_OUT_MS / 1000.0)))
    if fade_in > 0:
        arr[:fade_in] *= np.linspace(0.0, 1.0, fade_in, endpoint=True)
    if fade_out > 0:
        arr[-fade_out:] *= np.linspace(1.0, 0.0, fade_out, endpoint=True)
    arr[0] = 0.0
    arr[-1] = 0.0

    out = np.clip(np.rint(arr), -32767, 32767).astype(np.int16)
    if (len(out) & 1) == 1:
        out = np.concatenate([out, np.zeros(1, dtype=np.int16)])
    return out


def align_up(val: int, align: int) -> int:
    return (val + align - 1) & ~(align - 1)


def main():
    ctypes.windll.ole32.CoInitializeEx(None, 0)
    assert ctypes.windll.mfplat.MFStartup(0x00020070, 0) == 0

    payload = bytearray()
    entries = []

    try:
        print(f"{'Track':<20} {'Dur(s)':>7} {'Samples':>9} {'Bytes':>8} {'Offset':>10} {'SNR(dB)':>8}  Source")
        print("-" * 96)
        for name, rel_path, gain_q8, flags in BGM_TRACKS:
            full_path = os.path.join(MP3_ROOT, rel_path)
            raw = adpcm_mod.decode_mp3_mf(full_path, SAMPLE_RATE)
            proc = preprocess_bgm(raw)
            encoded = adpcm_mod.encode_ima_adpcm(proc)
            recon = adpcm_mod.decode_ima_adpcm(encoded, len(proc))
            snr = adpcm_mod.compute_snr_db(proc, recon)

            if snr < 12.0:
                raise RuntimeError(f"SNR too low ({snr:.2f} dB) for {name}")

            rel_offset = HEADER_SIZE + len(payload)
            assert (rel_offset % ALIGN_BYTES) == 0

            payload.extend(encoded)
            padded_len = align_up(len(encoded), ALIGN_BYTES)
            if padded_len > len(encoded):
                payload.extend(b"\x00" * (padded_len - len(encoded)))

            dur_s = len(proc) / SAMPLE_RATE
            print(
                f"{name:<20} {dur_s:7.2f} {len(proc):9d} {len(encoded):8d} "
                f"0x{rel_offset:08X} {snr:8.2f}  {os.path.basename(rel_path)}"
            )
            entries.append((rel_offset, len(encoded), len(proc), gain_q8, flags))
    finally:
        ctypes.windll.mfplat.MFShutdown()

    total_size = HEADER_SIZE + len(payload)
    if total_size > MAX_PACK_BYTES:
        raise RuntimeError(f"BGM pack too large: {total_size} bytes > {MAX_PACK_BYTES}")

    payload_crc32 = zlib.crc32(payload) & 0xFFFFFFFF

    hdr = bytearray()
    hdr.extend(struct.pack("<IIIIII", BGM_PACK_MAGIC, BGM_PACK_VERSION, SAMPLE_RATE, len(entries), total_size, payload_crc32))
    for i in range(BGM_MAX_TRACKS):
        if i < len(entries):
            offset, byte_len, sample_count, gain_q8, flags = entries[i]
            hdr.extend(struct.pack("<IIIHH", offset, byte_len, sample_count, gain_q8, flags))
        else:
            hdr.extend(struct.pack("<IIIHH", 0, 0, 0, 0, 0))
    assert len(hdr) <= HEADER_SIZE
    hdr.extend(b"\x00" * (HEADER_SIZE - len(hdr)))

    os.makedirs(os.path.dirname(OUT_BIN), exist_ok=True)
    with open(OUT_BIN, "wb") as f:
        f.write(hdr)
        f.write(payload)

    print("-" * 96)
    print(f"Wrote {OUT_BIN}")
    print(f"Total size: {total_size} bytes ({total_size / 1024.0:.2f} KB), payload CRC32: 0x{payload_crc32:08X}")


if __name__ == "__main__":
    main()
