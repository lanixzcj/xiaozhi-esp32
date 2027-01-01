#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Generate original gentle tones for the home-screen live face.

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
HEADER = BOARD / "live_face_sounds.h"
SAMPLE_RATE = 24000
TARGET_PEAK = 32767 * 10 ** (-14 / 20)

CUES = (
    ("kGiggle", "Giggle", 0.36),
    ("kSneeze", "Sneeze", 0.28),
    ("kDizzy", "Dizzy", 0.42),
    ("kHide", "Hide", 0.32),
    ("kReveal", "Reveal", 0.40),
    ("kClap", "Clap", 0.42),
    ("kHandsUp", "HandsUp", 0.40),
    ("kNod", "Nod", 0.42),
    ("kSpin", "Spin", 0.48),
    ("kStar", "Star", 0.28),
    ("kRainbow", "Rainbow", 0.54),
)


def envelope(t, start, end, attack=0.012, release=0.08):
    if t < start or t >= end:
        return 0.0
    return max(0.0, min((t - start) / attack, (end - t) / release, 1.0))


def tone(t, freq, start, length, gain=1.0):
    env = envelope(t, start, start + length, 0.008, 0.10)
    if env <= 0:
        return 0.0
    local = t - start
    decay = math.exp(-local * 6.5)
    return gain * env * decay * (
        math.sin(2 * math.pi * freq * t) + 0.18 * math.sin(4 * math.pi * freq * t)
    )


def render(name, duration):
    count = int(SAMPLE_RATE * duration)
    values = []
    noise = 0xC0FFEE
    for index in range(count):
        t = index / SAMPLE_RATE
        sample = 0.0
        if name == "Giggle":
            sample = tone(t, 784.0, 0.00, 0.12) + tone(t, 988.0, 0.10, 0.12, 0.85)
            sample += tone(t, 1175.0, 0.20, 0.14, 0.7)
        elif name == "Sneeze":
            noise = (1103515245 * noise + 12345) & 0x7FFFFFFF
            hiss = ((noise / 0x7FFFFFFF) * 2.0 - 1.0) * envelope(t, 0.04, 0.22, 0.01, 0.08)
            sample = tone(t, 420.0, 0.00, 0.08, 0.7) + 0.35 * hiss
            sample += tone(t, 660.0, 0.12, 0.12, 0.55)
        elif name == "Dizzy":
            wobble = 520.0 + 90.0 * math.sin(2 * math.pi * 7.0 * t)
            sample = envelope(t, 0.0, duration, 0.02, 0.12) * 0.7 * math.sin(
                2 * math.pi * wobble * t)
            sample += tone(t, 392.0, 0.18, 0.18, 0.4)
        elif name == "Hide":
            sample = tone(t, 523.25, 0.00, 0.14, 0.7) + tone(t, 392.00, 0.12, 0.16, 0.65)
        elif name == "Reveal":
            sample = tone(t, 659.25, 0.00, 0.12) + tone(t, 783.99, 0.10, 0.12)
            sample += tone(t, 1046.50, 0.20, 0.16, 0.8)
        elif name == "Clap":
            sample = tone(t, 880.0, 0.00, 0.10) + tone(t, 880.0, 0.16, 0.10, 0.9)
            sample += tone(t, 988.0, 0.30, 0.10, 0.8)
        elif name == "HandsUp":
            sample = tone(t, 523.25, 0.00, 0.12) + tone(t, 659.25, 0.12, 0.12)
            sample += tone(t, 783.99, 0.24, 0.14, 0.85)
        elif name == "Nod":
            sample = tone(t, 587.33, 0.00, 0.12, 0.8) + tone(t, 587.33, 0.18, 0.12, 0.8)
            sample += tone(t, 659.25, 0.32, 0.10, 0.7)
        elif name == "Spin":
            sample = tone(t, 659.25, 0.00, 0.10) + tone(t, 783.99, 0.10, 0.10)
            sample += tone(t, 987.77, 0.20, 0.10) + tone(t, 1174.7, 0.30, 0.14, 0.8)
        elif name == "Star":
            sample = tone(t, 1318.5, 0.00, 0.16, 0.8) + tone(t, 1760.0, 0.08, 0.16, 0.55)
        elif name == "Rainbow":
            sample = tone(t, 523.25, 0.00, 0.12) + tone(t, 659.25, 0.10, 0.12)
            sample += tone(t, 783.99, 0.20, 0.12) + tone(t, 1046.50, 0.32, 0.18, 0.85)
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
    return f"""// Generated by tools/generate_live_face_sounds.py. Do not edit by hand.
// Original synthesized UI tones (MIT). Not recordings and not a voice.
#pragma once
#include <cstddef>
#include <string_view>

namespace live_face_sounds {{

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

}}  // namespace live_face_sounds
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
            encode(render(name, duration), path, f"Original synthesized live-face {name} tone")
            ogg = path.read_bytes()
            playback_ms = validate(name, ogg, duration)
            print(f"{name}: {playback_ms} ms, {len(ogg)} bytes")
            encoded.append((symbol, name, ogg))
        text = header_text(encoded)
    if args.check:
        if not HEADER.exists() or HEADER.read_text() != text:
            raise SystemExit("Live-face sound header differs; regenerate without --check")
        print("Live-face sounds match")
    else:
        HEADER.write_text(text)
        print(f"Wrote {HEADER.name}")


if __name__ == "__main__":
    main()
