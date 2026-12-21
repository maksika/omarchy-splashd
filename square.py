#!/usr/bin/env python3
"""Synthesize the preview from the sequencer's time (ms) and pitch (Hz)."""
from pathlib import Path
import sys
import wave

out = Path(sys.argv[1])
rate = 48000
previous = hz = 0
with wave.open(str(out / "sequence.wav"), "wb") as wav:
    wav.setparams((1, 1, rate, 0, "NONE", ""))
    for line in (out / "score").read_text().splitlines():
        ms, pitch = map(int, line.split())
        count = (ms - previous) * rate // 1000
        if hz:
            wav.writeframesraw(bytes(116 if (2 * hz * i // rate) % 2 else 140 for i in range(count)))
        else:
            wav.writeframesraw(bytes([128]) * count)
        previous, hz = ms, pitch
