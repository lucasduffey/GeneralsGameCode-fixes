"""Writes the stand-in click: a tone of 60 ms that fades out. Usage: make-click.py <path of the .wav file>"""

import math
import struct
import sys
import wave

RATE = 22050
COUNT = RATE * 60 // 1000

samples = [round(12000 * (1 - i / COUNT) * math.sin(2 * math.pi * 1000 * i / RATE)) for i in range(COUNT)]
with wave.open(sys.argv[1], "wb") as file:
    file.setnchannels(1)
    file.setsampwidth(2)
    file.setframerate(RATE)
    file.writeframes(struct.pack(f"<{COUNT}h", *samples))
