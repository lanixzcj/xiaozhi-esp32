#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Generate original gentle tones for the toddler toys.

Synthesized UI sounds, not recordings and not a voice. FFmpeg/libopus encodes
each clip as mono 24 kHz CBR Ogg Opus with 60 ms packets. No network access.
"""

import argparse
import math
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_animal_sounds import ogg_packets, packet_duration_ms

BOARD = Path(__file__).resolve().parents[1]
HEADER = BOARD / "gentle_play_sounds.h"
SAMPLE_RATE = 24000
TARGET_PEAK = 32767 * 10 ** (-14 / 20)

# Public-domain nursery-rhyme openings, kept under the 3 s local-play limit.
SONGS = {
    "Star": [(0, 261.63), (1, 261.63), (2, 392.00), (3, 392.00), (4, 440.00), (5, 440.00),
             (6, 392.00), (8, 349.23), (9, 349.23), (10, 329.63), (11, 329.63), (12, 293.66),
             (13, 293.66), (14, 261.63)],
    "Tiger": [(0, 261.63), (1, 293.66), (2, 329.63), (3, 261.63), (4, 261.63), (5, 293.66),
              (6, 329.63), (7, 261.63)],
    "Boat": [(0, 261.63), (1, 261.63), (2, 261.63), (3, 293.66), (4, 329.63), (6, 329.63),
             (7, 293.66), (8, 329.63), (9, 349.23), (10, 392.00)],
    "Lamb": [(0, 329.63), (1, 293.66), (2, 261.63), (3, 293.66), (4, 329.63), (5, 329.63),
             (6, 329.63), (8, 293.66), (9, 293.66), (10, 293.66), (12, 329.63), (13, 392.00),
             (14, 392.00)],
}

CUES = (
    ("kPop", "Pop", 0.10),
    ("kRipple", "Ripple", 0.18),
    ("kStar", "Star", 2.70),
    ("kTiger", "Tiger", 1.80),
    ("kBoat", "Boat", 2.40),
    ("kLamb", "Lamb", 2.70),
    ("kC5", "C5", 0.28),
    ("kD5", "D5", 0.28),
    ("kE5", "E5", 0.28),
    ("kG5", "G5", 0.28),
    ("kA5", "A5", 0.28),
    ("kC6", "C6", 0.28),
    ("kStarHit", "StarHit", 0.30),
)

NOTES = {
    "C5": 523.25,
    "D5": 587.33,
    "E5": 659.25,
    "G5": 783.99,
    "A5": 880.00,
    "C6": 1046.50,
}


def envelope(t, start, end, attack=0.012, release=0.08):
    if t < start or t >= end:
        return 0.0
    return max(0.0, min((t - start) / attack, (end - t) / release, 1.0))


def music_box(t, freq, start, length=0.22):
    gain = envelope(t, start, start + length, 0.008, 0.12)
    if gain <= 0:
        return 0.0
    local = t - start
    decay = math.exp(-local * 7.5)
    return gain * decay * (
        math.sin(2 * math.pi * freq * t)
        + 0.22 * math.sin(4 * math.pi * freq * t)
        + 0.08 * math.sin(6 * math.pi * freq * t)
    )


def render(name, duration):
    count = int(SAMPLE_RATE * duration)
    values = []
    noise = 0xC0FFEE
    for index in range(count):
        t = index / SAMPLE_RATE
        sample = 0.0
        if name == "Pop":
            # Upward bubble chirp. Integrate frequency so the sweep stays continuous.
            progress = t / duration
            phase = 2 * math.pi * (560.0 * t + 0.5 * 620.0 * progress * t)
            sample = envelope(t, 0.0, duration, 0.004, 0.045) * math.sin(phase)
            sample += 0.18 * envelope(t, 0.0, duration, 0.003, 0.03) * math.sin(2 * phase)
        elif name == "Ripple":
            sample = envelope(t, 0.0, duration, 0.01, 0.08) * 0.55 * math.sin(
                2 * math.pi * 540.0 * t)
        elif name in SONGS:
            step = 0.18
            for beat, freq in SONGS[name]:
                sample += music_box(t, freq, beat * step)
        elif name in NOTES:
            sample = music_box(t, NOTES[name], 0.0, duration)
        else:
            sample = music_box(t, 659.25, 0.0, 0.16) + 0.45 * music_box(t, 987.77, 0.08, 0.18)
            noise = (1103515245 * noise + 12345) & 0x7FFFFFFF
        values.append(sample)
    peak = max(abs(value) for value in values)
    if peak <= 0:
        raise SystemExit(f"{name} is silent")
    gain = TARGET_PEAK / peak
    return b"".join(
        struct.pack("<h", max(-32767, min(32767, int(value * gain)))) for value in values
    )


def encode(pcm, destination, comment):
    subprocess.run(
        [
            "ffmpeg", "-v", "error", "-y", "-fflags", "+bitexact",
            "-f", "s16le", "-ar", str(SAMPLE_RATE), "-ac", "1", "-i", "pipe:0",
            "-map_metadata", "-1", "-c:a", "libopus", "-b:a", "24000", "-vbr", "off",
            "-application", "audio", "-frame_duration", "60", "-compression_level", "10",
            "-flags:a", "+bitexact", "-fflags", "+bitexact", "-serial_offset", "0",
            "-metadata", f"comment={comment}",
            str(destination),
        ],
        input=pcm, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )


def validate(name, ogg, duration):
    packets = ogg_packets(ogg)
    if packets[0][:8] != b"OpusHead" or packets[0][9] != 1:
        raise SystemExit(f"{name} must be mono Opus")
    if struct.unpack_from("<I", packets[0], 12)[0] != SAMPLE_RATE:
        raise SystemExit(f"{name} must be 24 kHz")
    if any(packet_duration_ms(packet) != 60 for packet in packets[2:]):
        raise SystemExit(f"{name} packets must be 60 ms")
    playback_ms = len(packets[2:]) * 60
    expect = int(duration * 1000)
    if not expect <= playback_ms <= expect + 60 or len(ogg) > 12 * 1024:
        raise SystemExit(f"{name} length out of range: {playback_ms} ms, {len(ogg)} bytes")
    if playback_ms > 3000:
        raise SystemExit(f"{name} exceeds the local playback limit")
    return playback_ms


def header_text(sounds):
    chunks = []
    for symbol, _name, ogg in sounds:
        rows = [
            "    " + ", ".join(f"0x{byte:02x}" for byte in ogg[i:i + 16]) + ","
            for i in range(0, len(ogg), 16)
        ]
        chunks.append(f"inline constexpr unsigned char {symbol}[] = {{\n" + "\n".join(rows) + "\n};")
    body = "\n\n".join(chunks)
    cases = "\n".join(
        f"        case Cue::{name}: data = {symbol}; size = sizeof({symbol}); break;"
        for symbol, name, _ogg in sounds[1:]
    )
    first_symbol, first_name, _ = sounds[0]
    return f"""// Generated by tools/generate_gentle_play_sounds.py. Do not edit by hand.
// Original synthesized UI tones (MIT). Not recordings and not a voice.
#pragma once
#include <cstddef>
#include <string_view>

namespace gentle_play_sounds {{

enum class Cue {{ {", ".join(name for _symbol, name, _ogg in sounds)} }};

// clang-format off
{body}
// clang-format on

inline std::string_view Get(Cue cue) {{
    const unsigned char* data = {first_symbol};
    size_t size = sizeof({first_symbol});
    switch (cue) {{
        case Cue::{first_name}: break;
{cases}
    }}
    return {{reinterpret_cast<const char*>(data), size}};
}}

}}  // namespace gentle_play_sounds
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    encoded = []
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        for symbol, name, duration in CUES:
            path = root / f"{name}.ogg"
            encode(render(name, duration), path, f"Original synthesized gentle-play {name} tone")
            ogg = path.read_bytes()
            playback_ms = validate(name, ogg, duration)
            print(f"{name}: {playback_ms} ms, {len(ogg)} bytes")
            encoded.append((symbol, name, ogg))
        text = header_text(encoded)
    if args.check:
        if not HEADER.exists() or HEADER.read_text() != text:
            raise SystemExit("Gentle-play sound header differs; regenerate without --check")
        print("Gentle-play sounds match")
    else:
        HEADER.write_text(text)
        print(f"Wrote {HEADER.name}")


if __name__ == "__main__":
    main()
