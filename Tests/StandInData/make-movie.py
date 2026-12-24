"""Writes the stand-in logo movie: two seconds of a bar that moves over a blue ground, with a tone.

The file has no compression, and is an AVI file in spite of its name. FFmpeg looks at the content.
Usage: make-movie.py <path of the .bik file>
"""

import math
import struct
import sys

WIDTH, HEIGHT, FRAMES_PER_SECOND, FRAME_COUNT, RATE = 48, 36, 10, 20, 8000
SAMPLES_PER_FRAME = RATE // FRAMES_PER_SECOND
BLUE, YELLOW = bytes((160, 64, 0)), bytes((0, 200, 255))


def chunk(name, content):
    return name + struct.pack("<I", len(content)) + content + b"\0" * (len(content) % 2)


def stream(header, form):
    return chunk(b"LIST", b"strl" + chunk(b"strh", header) + chunk(b"strf", form))


parts = b""
index = b""
for frame in range(FRAME_COUNT):
    bar = frame * (WIDTH - 8) // (FRAME_COUNT - 1)
    picture = (BLUE * bar + YELLOW * 8 + BLUE * (WIDTH - 8 - bar)) * HEIGHT
    first = frame * SAMPLES_PER_FRAME
    sound = [round(6000 * math.sin(2 * math.pi * 440 * i / RATE)) for i in range(first, first + SAMPLES_PER_FRAME)]
    for name, content in ((b"01wb", struct.pack(f"<{len(sound)}h", *sound)), (b"00db", picture)):
        index += name + struct.pack("<3I", 0x10, len(parts) + 4, len(content))
        parts += chunk(name, content)

size = WIDTH * HEIGHT * 3
headers = (
    chunk(b"avih", struct.pack("<14I", 1000000 // FRAMES_PER_SECOND, 0, 0, 0x10, FRAME_COUNT, 0, 2, 0, WIDTH, HEIGHT, 0, 0, 0, 0))
    + stream(
        b"vids" + struct.pack("<11I4H", 0, 0, 0, 0, 1, FRAMES_PER_SECOND, 0, FRAME_COUNT, size, 0xFFFFFFFF, 0, 0, 0, WIDTH, HEIGHT),
        struct.pack("<3I2H6I", 40, WIDTH, HEIGHT, 1, 24, 0, size, 0, 0, 0, 0),
    )
    + stream(
        b"auds" + struct.pack("<11I4H", 0, 0, 0, 0, 1, RATE, 0, FRAME_COUNT * SAMPLES_PER_FRAME, 0, 0xFFFFFFFF, 2, 0, 0, 0, 0),
        struct.pack("<2H2I2H", 1, 1, RATE, RATE * 2, 2, 16),
    )
)
content = b"AVI " + chunk(b"LIST", b"hdrl" + headers) + chunk(b"LIST", b"movi" + parts) + chunk(b"idx1", index)
with open(sys.argv[1], "wb") as file:
    file.write(chunk(b"RIFF", content))
