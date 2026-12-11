"""Convert rendered English TTS WAV clips into PROGMEM 4-bit IMA ADPCM data.

Usage:
    python tools/generate_voice_header.py --wav-dir <dir> --out firmware/SunriseAlarm/voice_data.h
"""

import argparse
import os
import wave
import numpy as np

SAMPLE_RATE = 16000
TARGET_PEAK = 29500
TRIM_THRESHOLD = 180
MARGIN_SAMPLES = int(0.015 * SAMPLE_RATE)  # 15 ms
FADE_SAMPLES = int(0.005 * SAMPLE_RATE)    # 5 ms

WORDS = [
    ("its", "VW_ITS"),
    ("oh", "VW_OH"),
    ("zero", "VW_ZERO"),
    ("one", "VW_ONE"),
    ("two", "VW_TWO"),
    ("three", "VW_THREE"),
    ("four", "VW_FOUR"),
    ("five", "VW_FIVE"),
    ("six", "VW_SIX"),
    ("seven", "VW_SEVEN"),
    ("eight", "VW_EIGHT"),
    ("nine", "VW_NINE"),
    ("ten", "VW_TEN"),
    ("eleven", "VW_ELEVEN"),
    ("twelve", "VW_TWELVE"),
    ("thirteen", "VW_THIRTEEN"),
    ("fourteen", "VW_FOURTEEN"),
    ("fifteen", "VW_FIFTEEN"),
    ("sixteen", "VW_SIXTEEN"),
    ("seventeen", "VW_SEVENTEEN"),
    ("eighteen", "VW_EIGHTEEN"),
    ("nineteen", "VW_NINETEEN"),
    ("twenty", "VW_TWENTY"),
    ("thirty", "VW_THIRTY"),
    ("forty", "VW_FORTY"),
    ("fifty", "VW_FIFTY"),
    ("oclock", "VW_OCLOCK"),
    ("am", "VW_AM"),
    ("pm", "VW_PM"),
    ("midnight", "VW_MIDNIGHT"),
    ("noon", "VW_NOON"),
]

INDEX_TABLE = [
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
]

STEP_TABLE = [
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


def load_wav_mono_16k(path: str) -> np.ndarray:
    with wave.open(path, "rb") as wf:
        ch = wf.getnchannels()
        sw = wf.getsampwidth()
        sr = wf.getframerate()
        raw = wf.readframes(wf.getnframes())
    if sw != 2:
        raise ValueError(f"{path}: expected 16-bit PCM, got {sw * 8}-bit")
    pcm = np.frombuffer(raw, dtype=np.int16).astype(np.float64)
    if ch > 1:
        pcm = pcm.reshape(-1, ch).mean(axis=1)
    if sr != SAMPLE_RATE:
        old_x = np.linspace(0.0, 1.0, len(pcm), endpoint=False)
        new_len = max(1, int(round(len(pcm) * SAMPLE_RATE / sr)))
        new_x = np.linspace(0.0, 1.0, new_len, endpoint=False)
        pcm = np.interp(new_x, old_x, pcm)
    return pcm


def preprocess(pcm: np.ndarray) -> np.ndarray:
    # Remove DC offset
    pcm = pcm - np.mean(pcm)
    # Trim leading/trailing silence
    active = np.where(np.abs(pcm) > TRIM_THRESHOLD)[0]
    if len(active) > 0:
        start = max(0, int(active[0]) - MARGIN_SAMPLES)
        end = min(len(pcm), int(active[-1]) + 1 + MARGIN_SAMPLES)
        pcm = pcm[start:end]
    # Normalize peak amplitude to TARGET_PEAK
    peak = float(np.max(np.abs(pcm))) if len(pcm) else 0.0
    if peak > 1.0:
        pcm = pcm * (TARGET_PEAK / peak)
    # Apply short fade-in / fade-out to prevent inter-word clicks
    fade_n = min(FADE_SAMPLES, len(pcm) // 4)
    if fade_n > 0:
        ramp = np.linspace(0.0, 1.0, fade_n)
        pcm[:fade_n] *= ramp
        pcm[-fade_n:] *= ramp[::-1]
    return np.clip(np.round(pcm), -32768, 32767).astype(np.int16)


def encode_ima_adpcm(samples: np.ndarray) -> bytes:
    """Standard 4-bit IMA ADPCM encoder (low nibble first, high nibble second)."""
    predictor = 0
    step_index = 0
    out = bytearray()
    packed = 0
    low_next = True

    for sample in samples:
        s = int(sample)
        step = STEP_TABLE[step_index]
        diff = s - predictor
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
            predictor -= vpdiff
        else:
            predictor += vpdiff

        if predictor > 32767:
            predictor = 32767
        elif predictor < -32768:
            predictor = -32768

        step_index += INDEX_TABLE[nibble]
        if step_index < 0:
            step_index = 0
        elif step_index > 88:
            step_index = 88

        if low_next:
            packed = nibble & 0x0F
            low_next = False
        else:
            packed |= (nibble & 0x0F) << 4
            out.append(packed)
            low_next = True

    if not low_next:
        out.append(packed)
    return bytes(out)


def decode_ima_adpcm(data: bytes, sample_count: int) -> np.ndarray:
    """Reference decoder matching C++ firmware voice.h bit-for-bit."""
    predictor = 0
    step_index = 0
    out = np.zeros(sample_count, dtype=np.int16)
    idx = 0
    for byte in data:
        for shift in (0, 4):
            if idx >= sample_count:
                break
            nibble = (byte >> shift) & 0x0F
            step = STEP_TABLE[step_index]
            vpdiff = step >> 3
            if nibble & 4:
                vpdiff += step
            if nibble & 2:
                vpdiff += step >> 1
            if nibble & 1:
                vpdiff += step >> 2
            if nibble & 8:
                predictor -= vpdiff
            else:
                predictor += vpdiff
            if predictor > 32767:
                predictor = 32767
            elif predictor < -32768:
                predictor = -32768
            step_index += INDEX_TABLE[nibble]
            if step_index < 0:
                step_index = 0
            elif step_index > 88:
                step_index = 88
            out[idx] = predictor
            idx += 1
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--wav-dir", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--verify-wav", default="")
    args = parser.parse_args()

    clips = []
    total_bytes = 0
    total_samples = 0
    snr_list = []

    for key, enum_name in WORDS:
        wav_path = os.path.join(args.wav_dir, f"{key}.wav")
        pcm = preprocess(load_wav_mono_16k(wav_path))
        adpcm = encode_ima_adpcm(pcm)
        decoded = decode_ima_adpcm(adpcm, len(pcm))
        noise = pcm.astype(np.float64) - decoded.astype(np.float64)
        sig_pow = float(np.mean(pcm.astype(np.float64) ** 2))
        noise_pow = float(np.mean(noise ** 2)) + 1e-12
        snr_db = 10.0 * np.log10(sig_pow / noise_pow)
        snr_list.append(snr_db)

        clips.append((key, enum_name, adpcm, len(pcm), decoded))
        total_bytes += len(adpcm)
        total_samples += len(pcm)

    # Write C++ header
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    lines = [
        "#pragma once",
        "",
        "// Auto-generated by tools/generate_voice_header.py — do not edit by hand.",
        "// Encoding: 4-bit IMA ADPCM, 16000 Hz mono, initial predictor=0, stepIndex=0.",
        "",
        "#include <Arduino.h>",
        "#include <pgmspace.h>",
        "",
        f"constexpr uint32_t VOICE_SAMPLE_RATE = {SAMPLE_RATE};",
        "",
        "enum VoiceWord : uint8_t {",
    ]
    for _, enum_name, _, _, _ in clips:
        lines.append(f"  {enum_name},")
    lines.append("  VW_COUNT")
    lines.append("};")
    lines.append("")
    lines.append("struct VoiceClip {")
    lines.append("  const uint8_t* data;")
    lines.append("  uint16_t byteLen;")
    lines.append("  uint32_t sampleCount;")
    lines.append("};")
    lines.append("")

    for key, _, adpcm, n_samples, _ in clips:
        arr_name = f"VOICE_DATA_{key.upper()}"
        lines.append(f"// '{key}': {n_samples} samples ({n_samples / SAMPLE_RATE:.2f} s), {len(adpcm)} bytes")
        lines.append(f"static const uint8_t {arr_name}[] PROGMEM = {{")
        for i in range(0, len(adpcm), 16):
            chunk = ", ".join(f"0x{b:02X}" for b in adpcm[i : i + 16])
            lines.append(f"  {chunk},")
        lines.append("};")
        lines.append("")

    lines.append("static const VoiceClip VOICE_CLIPS[VW_COUNT] PROGMEM = {")
    for key, _, adpcm, n_samples, _ in clips:
        arr_name = f"VOICE_DATA_{key.upper()}"
        lines.append(f"  {{ {arr_name}, {len(adpcm)}, {n_samples} }},")
    lines.append("};")
    lines.append("")

    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))

    print(
        f"Generated {args.out}: {len(clips)} words, "
        f"{total_samples / SAMPLE_RATE:.2f} s total audio, "
        f"{total_bytes} bytes ({total_bytes / 1024:.1f} KiB) PROGMEM, "
        f"mean ADPCM SNR={np.mean(snr_list):.1f} dB"
    )

    if args.verify_wav:
        clip_map = {k: dec for k, _, _, _, dec in clips}
        gap = np.zeros(int(0.065 * SAMPLE_RATE), dtype=np.int16)
        phrase = np.concatenate([
            clip_map["its"], gap,
            clip_map["three"], gap,
            clip_map["forty"], gap,
            clip_map["two"], gap,
            clip_map["am"],
        ])
        with wave.open(args.verify_wav, "wb") as wf:
            wf.setnchannels(1)
            wf.setsampwidth(2)
            wf.setframerate(SAMPLE_RATE)
            wf.writeframes(phrase.tobytes())
        print(f"Saved sample stitched phrase: {args.verify_wav}")


if __name__ == "__main__":
    main()
