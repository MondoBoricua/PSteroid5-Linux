#!/usr/bin/env python3
"""Generate thrust_loop_pcm.hpp from ps5/sounds/thrust_loop.wav (Kenney, CC0)."""
import sys
import wave
from pathlib import Path


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <input.wav> <output.hpp>", file=sys.stderr)
        return 2
    src = Path(sys.argv[1])
    dst = Path(sys.argv[2])
    with wave.open(str(src), "rb") as w:
        params = (w.getframerate(), w.getnchannels(), w.getsampwidth())
        if params != (48000, 1, 2):
            raise SystemExit(f"{src}: expected 48 kHz mono 16-bit PCM, got {params}")
        pcm = w.readframes(w.getnframes())
    samples = [int.from_bytes(pcm[i : i + 2], "little", signed=True) for i in range(0, len(pcm), 2)]
    rows = ",\n".join(
        ",".join(str(v) for v in samples[i : i + 32]) for i in range(0, len(samples), 32)
    )
    dst.parent.mkdir(parents=True, exist_ok=True)
    content = (
        "#pragma once\n"
        "// Generated from ps5/sounds/thrust_loop.wav (Kenney Sci-Fi Sounds, CC0).\n"
        "#include <cstddef>\n"
        "#include <cstdint>\n"
        "namespace cssteroids::sound {\n"
        f"inline constexpr size_t thrust_loop_frames = {len(samples)};\n"
        f"inline const int16_t thrust_loop_pcm[thrust_loop_frames] = {{\n{rows}}};\n"
        "}\n"
    )
    if dst.exists() and dst.read_text(encoding="utf-8") == content:
        return 0
    dst.write_text(content, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
