#!/usr/bin/env python3
"""
Convert 17 original Carrot Fantasy MP3 sound effects into 11,025 Hz 4-bit
IMA-ADPCM C arrays for STM32F103VE internal Flash storage.

Uses Windows Media Foundation (mfplat.dll + mfreadwrite.dll via ctypes) so no
external ffmpeg binary is required.
"""

import ctypes
from ctypes import wintypes, byref, POINTER, c_void_p, c_uint32, c_int32, c_int64
import math
import os
import uuid
import numpy as np
from scipy.signal import butter, sosfiltfilt

MP3_ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "CarrotTD_Audio", "MP3"))
OUT_H = r"D:\CarrotTD\CarrotTD_F103VE\User\APP\game_sfx_data.h"
OUT_C = r"D:\CarrotTD\CarrotTD_F103VE\User\APP\game_sfx_data.c"

SAMPLE_RATE = 11025
TRIM_THRESH = 120
TAIL_MARGIN_MS = 15
FADE_IN_MS = 3
FADE_OUT_MS = 5
NORM_PEAK = 29500.0

# (enum_name, c_symbol_suffix, relative_mp3_path, priority, gain_q8, min_interval_ms, max_dur_s)
SFX_LIST = [
    ("AUDIO_SFX_BUILD",        "build",        r"03_carrot_build\04_TowerBulid.mp3",   3, 230,  40, 2.0),
    ("AUDIO_SFX_UPGRADE",      "upgrade",      r"03_carrot_build\05_TowerUpdata.mp3",  3, 230,  40, 2.0),
    ("AUDIO_SFX_SELL",         "sell",         r"03_carrot_build\06_TowerSell.mp3",    3, 230,  40, 1.5),
    ("AUDIO_SFX_SELECT",       "select",       r"03_carrot_build\07_TowerSelect.mp3",  2, 210,  50, 1.0),
    ("AUDIO_SFX_FAULT",        "fault",        r"05_level_ui\10_SelectFault.mp3",      3, 230,  40, 1.0),
    ("AUDIO_SFX_SHOOT_BOTTLE", "shoot_bottle", r"04_towers\01_Bottle.mp3",             1, 150, 110, 1.0),
    ("AUDIO_SFX_SHOOT_ICE",    "shoot_ice",    r"04_towers\03_Star.mp3",               1, 150, 110, 1.0),
    ("AUDIO_SFX_SHOOT_CANNON", "shoot_cannon", r"04_towers\16_Anchor.mp3",             1, 150, 110, 1.2),
    ("AUDIO_SFX_KILL",         "kill",         r"06_monsters\04_Land111.mp3",          2, 210,  50, 1.0),
    ("AUDIO_SFX_KILL_BOSS",    "kill_boss",    r"06_monsters\01_BigBoss.mp3",          4, 240,  40, 1.5),
    ("AUDIO_SFX_OBJ_CLEAR",    "obj_clear",    r"05_level_ui\12_Object.mp3",           3, 230,  40, 1.5),
    ("AUDIO_SFX_HURT",         "hurt",         r"03_carrot_build\01_carrot1.mp3",      5, 255,  60, 1.5),
    ("AUDIO_SFX_COUNTDOWN",    "countdown",    r"05_level_ui\01_CountDown.mp3",        4, 240,  40, 1.5),
    ("AUDIO_SFX_GO",           "go",           r"05_level_ui\02_GO.mp3",               5, 255,  60, 2.0),
    ("AUDIO_SFX_FINAL_WAVE",   "final_wave",   r"05_level_ui\03_Finalwave.mp3",        5, 255,  60, 2.0),
    ("AUDIO_SFX_WIN",          "win",          r"05_level_ui\04_Perfect.mp3",          6, 255, 100, 3.2),
    ("AUDIO_SFX_LOSE",         "lose",         r"05_level_ui\05_Lose.mp3",             6, 255, 100, 3.5),
]

# Standard IMA-ADPCM tables
IMA_INDEX_TABLE = [
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
]

IMA_STEP_TABLE = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]


class GUID(ctypes.Structure):
    _fields_ = [
        ("Data1", c_uint32),
        ("Data2", wintypes.WORD),
        ("Data3", wintypes.WORD),
        ("Data4", ctypes.c_ubyte * 8),
    ]


def make_guid(s: str) -> GUID:
    return GUID.from_buffer_copy(uuid.UUID(s).bytes_le)


def vcall(obj, idx, restype, argtypes, *args):
    vtbl = ctypes.cast(obj, POINTER(POINTER(c_void_p)))[0]
    fn = ctypes.WINFUNCTYPE(restype, c_void_p, *argtypes)(vtbl[idx])
    return fn(obj, *args)


MF_MT_MAJOR_TYPE = make_guid("48eba18e-f8c9-4687-bf11-0a74c9f96a8f")
MF_MT_SUBTYPE = make_guid("f7e34c9a-42e8-4714-b74b-cb29d72c35e5")
MFMediaType_Audio = make_guid("73647561-0000-0010-8000-00aa00389b71")
MFAudioFormat_PCM = make_guid("00000001-0000-0010-8000-00aa00389b71")
MF_MT_AUDIO_NUM_CHANNELS = make_guid("37e48bf5-645e-4c5b-89de-ada9e29b696a")
MF_MT_AUDIO_SAMPLES_PER_SECOND = make_guid("5faeeae7-0290-4c31-9e8a-c534f68d9dba")
MF_MT_AUDIO_BITS_PER_SAMPLE = make_guid("f2deb57f-40fa-4764-aa33-ed4f2d1ff669")
MF_SOURCE_READER_FIRST_AUDIO_STREAM = 0xFFFFFFFD
MF_SOURCE_READERF_ENDOFSTREAM = 0x00000002


def decode_mp3_mf(path: str, sample_rate: int = SAMPLE_RATE) -> np.ndarray:
    mfplat = ctypes.windll.mfplat
    mfrw = ctypes.windll.mfreadwrite

    if not os.path.isfile(path):
        raise FileNotFoundError(f"MP3 not found: {path}")

    reader = c_void_p()
    hr = mfrw.MFCreateSourceReaderFromURL(ctypes.c_wchar_p(path), None, byref(reader))
    if hr != 0 or not reader.value:
        raise RuntimeError(f"MFCreateSourceReaderFromURL failed ({hr:#x}) for {path}")

    mt = c_void_p()
    try:
        hr = mfplat.MFCreateMediaType(byref(mt))
        if hr != 0 or not mt.value:
            raise RuntimeError(f"MFCreateMediaType failed ({hr:#x})")

        # IMFAttributes::SetGUID = 24, SetUINT32 = 21
        assert vcall(mt, 24, c_int32, [POINTER(GUID), POINTER(GUID)], byref(MF_MT_MAJOR_TYPE), byref(MFMediaType_Audio)) == 0
        assert vcall(mt, 24, c_int32, [POINTER(GUID), POINTER(GUID)], byref(MF_MT_SUBTYPE), byref(MFAudioFormat_PCM)) == 0
        assert vcall(mt, 21, c_int32, [POINTER(GUID), c_uint32], byref(MF_MT_AUDIO_NUM_CHANNELS), 1) == 0
        assert vcall(mt, 21, c_int32, [POINTER(GUID), c_uint32], byref(MF_MT_AUDIO_SAMPLES_PER_SECOND), sample_rate) == 0
        assert vcall(mt, 21, c_int32, [POINTER(GUID), c_uint32], byref(MF_MT_AUDIO_BITS_PER_SAMPLE), 16) == 0

        # IMFSourceReader::SetCurrentMediaType = 7
        hr = vcall(reader, 7, c_int32, [c_uint32, POINTER(c_uint32), c_void_p], MF_SOURCE_READER_FIRST_AUDIO_STREAM, None, mt)
        if hr != 0:
            raise RuntimeError(f"SetCurrentMediaType failed ({hr:#x}) for {path}")

        # Verify actual negotiated format (GetCurrentMediaType = 6, GetUINT32 = 7)
        act_mt = c_void_p()
        assert vcall(reader, 6, c_int32, [c_uint32, POINTER(c_void_p)], MF_SOURCE_READER_FIRST_AUDIO_STREAM, byref(act_mt)) == 0
        try:
            sr = c_uint32()
            ch = c_uint32()
            bps = c_uint32()
            vcall(act_mt, 7, c_int32, [POINTER(GUID), POINTER(c_uint32)], byref(MF_MT_AUDIO_SAMPLES_PER_SECOND), byref(sr))
            vcall(act_mt, 7, c_int32, [POINTER(GUID), POINTER(c_uint32)], byref(MF_MT_AUDIO_NUM_CHANNELS), byref(ch))
            vcall(act_mt, 7, c_int32, [POINTER(GUID), POINTER(c_uint32)], byref(MF_MT_AUDIO_BITS_PER_SAMPLE), byref(bps))
            if sr.value != sample_rate or ch.value != 1 or bps.value != 16:
                raise RuntimeError(f"Unexpected MF format ({sr.value}Hz, {ch.value}ch, {bps.value}bit) for {path}")
        finally:
            if act_mt.value:
                vcall(act_mt, 2, c_uint32, [])

        pcm = bytearray()
        while True:
            sidx = c_uint32()
            flags = c_uint32()
            ts = c_int64()
            sample = c_void_p()
            # IMFSourceReader::ReadSample = 9
            hr = vcall(
                reader, 9, c_int32,
                [c_uint32, c_uint32, POINTER(c_uint32), POINTER(c_uint32), POINTER(c_int64), POINTER(c_void_p)],
                MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, byref(sidx), byref(flags), byref(ts), byref(sample),
            )
            if hr != 0:
                raise RuntimeError(f"ReadSample failed ({hr:#x}) for {path}")
            if flags.value & MF_SOURCE_READERF_ENDOFSTREAM:
                if sample.value:
                    vcall(sample, 2, c_uint32, [])
                break
            if sample.value:
                buf = c_void_p()
                try:
                    # IMFSample::ConvertToContiguousBuffer = 41
                    hr = vcall(sample, 41, c_int32, [POINTER(c_void_p)], byref(buf))
                    if hr != 0 or not buf.value:
                        raise RuntimeError(f"ConvertToContiguousBuffer failed ({hr:#x})")
                    ptr = c_void_p()
                    maxl = c_uint32()
                    curl = c_uint32()
                    # IMFMediaBuffer::Lock = 3, Unlock = 4
                    hr = vcall(buf, 3, c_int32, [POINTER(c_void_p), POINTER(c_uint32), POINTER(c_uint32)], byref(ptr), byref(maxl), byref(curl))
                    if hr != 0:
                        raise RuntimeError(f"Buffer Lock failed ({hr:#x})")
                    try:
                        if curl.value > 0:
                            pcm.extend(ctypes.string_at(ptr.value, curl.value))
                    finally:
                        vcall(buf, 4, c_int32, [])
                finally:
                    if buf.value:
                        vcall(buf, 2, c_uint32, [])
                    vcall(sample, 2, c_uint32, [])
    finally:
        if mt.value:
            vcall(mt, 2, c_uint32, [])
        if reader.value:
            vcall(reader, 2, c_uint32, [])

    if len(pcm) < 4:
        raise RuntimeError(f"Decoded PCM too short ({len(pcm)} bytes) for {path}")

    return np.frombuffer(pcm, dtype=np.int16).copy()


def preprocess_pcm(samples: np.ndarray, max_dur_s: float) -> np.ndarray:
    arr = samples.astype(np.float64)

    # Trim leading/trailing near-silence (< TRIM_THRESH) with 15ms tail margin
    active = np.nonzero(np.abs(arr) >= TRIM_THRESH)[0]
    if active.size == 0:
        raise RuntimeError("Audio clip is completely silent after threshold check")

    tail_margin = int(round(SAMPLE_RATE * TAIL_MARGIN_MS / 1000.0))
    start = max(0, int(active[0]) - 8)
    end = min(len(arr), int(active[-1]) + 1 + tail_margin)
    arr = arr[start:end]

    # Enforce maximum duration cap
    max_samples = int(round(SAMPLE_RATE * max_dur_s))
    if len(arr) > max_samples:
        arr = arr[:max_samples]

    # Gentle 4th-order Butterworth low-pass at 4.2 kHz to reduce IMA-ADPCM slope overload
    sos = butter(4, 4200.0 / (SAMPLE_RATE / 2.0), btype="low", output="sos")
    arr = sosfiltfilt(sos, arr)

    # Peak normalize to ~90% of 32767 (29500)
    peak = float(np.max(np.abs(arr)))
    if peak < 1.0:
        raise RuntimeError("Audio clip peak amplitude is zero")
    arr = arr * (NORM_PEAK / peak)

    # Apply 3ms linear fade-in and 5ms linear fade-out so clip starts/ends at 0
    fade_in = min(len(arr) // 2, int(round(SAMPLE_RATE * FADE_IN_MS / 1000.0)))
    fade_out = min(len(arr) // 2, int(round(SAMPLE_RATE * FADE_OUT_MS / 1000.0)))
    if fade_in > 0:
        arr[:fade_in] *= np.linspace(0.0, 1.0, fade_in, endpoint=True)
    if fade_out > 0:
        arr[-fade_out:] *= np.linspace(1.0, 0.0, fade_out, endpoint=True)
    arr[0] = 0.0
    arr[-1] = 0.0

    # Round and clamp to signed 16-bit
    out = np.clip(np.rint(arr), -32767, 32767).astype(np.int16)

    # Pad final odd sample with 0 so nibble packing is exact
    if (len(out) & 1) == 1:
        out = np.concatenate([out, np.zeros(1, dtype=np.int16)])

    return out


def encode_ima_adpcm(samples: np.ndarray) -> bytes:
    """Encode signed 16-bit mono PCM into standard 4-bit IMA-ADPCM.
    Initial state: predictor = 0, step_idx = 0.
    Low nibble = even sample, high nibble = odd sample.
    """
    pred = 0
    step_idx = 0
    out = bytearray()
    low_nibble = 0

    for i, s in enumerate(samples):
        sample = int(s)
        step = IMA_STEP_TABLE[step_idx]
        diff = sample - pred
        nibble = 0
        if diff < 0:
            nibble = 8
            diff = -diff

        vpdiff = step >> 3
        if diff >= step:
            nibble |= 4
            diff -= step
            vpdiff += step
        step >>= 1
        if diff >= step:
            nibble |= 2
            diff -= step
            vpdiff += step
        step >>= 1
        if diff >= step:
            nibble |= 1
            vpdiff += step

        if nibble & 8:
            pred -= vpdiff
        else:
            pred += vpdiff

        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768

        step_idx += IMA_INDEX_TABLE[nibble]
        if step_idx < 0:
            step_idx = 0
        elif step_idx > 88:
            step_idx = 88

        if (i & 1) == 0:
            low_nibble = nibble & 0x0F
        else:
            out.append(low_nibble | ((nibble & 0x0F) << 4))

    return bytes(out)


def decode_ima_adpcm(data: bytes, sample_count: int) -> np.ndarray:
    """Round-trip decoder matching the C implementation on STM32."""
    pred = 0
    step_idx = 0
    out = np.empty(sample_count, dtype=np.int16)

    for i in range(sample_count):
        b = data[i >> 1]
        nibble = (b & 0x0F) if ((i & 1) == 0) else ((b >> 4) & 0x0F)
        step = IMA_STEP_TABLE[step_idx]
        vpdiff = step >> 3
        if nibble & 4:
            vpdiff += step
        if nibble & 2:
            vpdiff += step >> 1
        if nibble & 1:
            vpdiff += step >> 2

        if nibble & 8:
            pred -= vpdiff
        else:
            pred += vpdiff

        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768

        step_idx += IMA_INDEX_TABLE[nibble]
        if step_idx < 0:
            step_idx = 0
        elif step_idx > 88:
            step_idx = 88

        out[i] = pred

    return out


def compute_snr_db(orig: np.ndarray, recon: np.ndarray) -> float:
    o = orig.astype(np.float64)
    err = o - recon.astype(np.float64)
    sig_pow = float(np.mean(o * o))
    err_pow = float(np.mean(err * err))
    if err_pow <= 0.0:
        return 99.9
    if sig_pow <= 0.0:
        return -99.9
    return 10.0 * math.log10(sig_pow / err_pow)


def format_c_bytes(data: bytes, cols: int = 16) -> str:
    lines = []
    for i in range(0, len(data), cols):
        chunk = data[i:i + cols]
        lines.append("    " + ", ".join(f"0x{b:02X}u" for b in chunk) + ",")
    return "\n".join(lines)


def main():
    ctypes.windll.ole32.CoInitializeEx(None, 0)
    assert ctypes.windll.mfplat.MFStartup(0x00020070, 0) == 0

    encoded_clips = []
    total_bytes = 0
    total_samples = 0

    try:
        print(f"{'ID':<24} {'Dur(s)':>6} {'Samples':>8} {'Bytes':>7} {'SNR(dB)':>8}  Source")
        print("-" * 92)
        for enum_name, sym, rel_path, prio, gain_q8, min_iv_ms, max_dur_s in SFX_LIST:
            full_path = os.path.join(MP3_ROOT, rel_path)
            raw = decode_mp3_mf(full_path, SAMPLE_RATE)
            proc = preprocess_pcm(raw, max_dur_s)
            adpcm = encode_ima_adpcm(proc)
            recon = decode_ima_adpcm(adpcm, len(proc))
            snr = compute_snr_db(proc, recon)

            dur_s = len(proc) / SAMPLE_RATE
            total_bytes += len(adpcm)
            total_samples += len(proc)
            print(f"{enum_name:<24} {dur_s:6.3f} {len(proc):8d} {len(adpcm):7d} {snr:8.2f}  {os.path.basename(rel_path)}")

            if snr < 12.0:
                raise RuntimeError(f"SNR too low ({snr:.2f} dB) for {enum_name}")

            encoded_clips.append((enum_name, sym, rel_path, adpcm, len(proc), prio, gain_q8, min_iv_ms))

        print("-" * 92)
        print(f"TOTAL: {len(encoded_clips)} clips, {total_samples} samples ({total_samples / SAMPLE_RATE:.2f}s), {total_bytes} bytes ({total_bytes / 1024.0:.2f} KB)")
    finally:
        ctypes.windll.mfplat.MFShutdown()

    os.makedirs(os.path.dirname(OUT_H), exist_ok=True)

    with open(OUT_H, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(
"""#ifndef __GAME_SFX_DATA_H__
#define __GAME_SFX_DATA_H__

#include <stdint.h>

#define GAME_SFX_SAMPLE_RATE    11025u
#define GAME_SFX_CLIP_COUNT     17u

typedef struct {
    const uint8_t *data;
    uint32_t       sample_count;
    uint8_t        priority;
    uint8_t        gain_q8;
    uint16_t       min_interval_ms;
} GameSfxClip_t;

extern const GameSfxClip_t g_game_sfx_clips[GAME_SFX_CLIP_COUNT];

#endif /* __GAME_SFX_DATA_H__ */
"""
        )

    with open(OUT_C, "w", encoding="utf-8", newline="\n") as fc:
        fc.write("/* Auto-generated by Tools/gen_sfx_adpcm.py -- DO NOT EDIT MANUALLY. */\n")
        fc.write("/* Format: 11,025 Hz mono 4-bit IMA-ADPCM (low nibble = even sample). */\n")
        fc.write(f"/* Total compressed size: {total_bytes} bytes ({total_bytes / 1024.0:.2f} KB). */\n\n")
        fc.write('#include "game_sfx_data.h"\n\n')

        for enum_name, sym, rel_path, adpcm, n_samples, prio, gain_q8, min_iv_ms in encoded_clips:
            fc.write(f"/* {enum_name}: {n_samples} samples ({n_samples / SAMPLE_RATE:.3f}s), {len(adpcm)} bytes */\n")
            fc.write(f"static const uint8_t s_sfx_{sym}[{len(adpcm)}] = {{\n")
            fc.write(format_c_bytes(adpcm, 16))
            fc.write("\n};\n\n")

        fc.write("const GameSfxClip_t g_game_sfx_clips[GAME_SFX_CLIP_COUNT] = {\n")
        for enum_name, sym, rel_path, adpcm, n_samples, prio, gain_q8, min_iv_ms in encoded_clips:
            fc.write(
                f"    {{ s_sfx_{sym}, {n_samples}u, {prio}u, {gain_q8}u, {min_iv_ms}u }}, /* {enum_name} */\n"
            )
        fc.write("};\n")

    print(f"Wrote:\n  {OUT_H}\n  {OUT_C}")


if __name__ == "__main__":
    main()
