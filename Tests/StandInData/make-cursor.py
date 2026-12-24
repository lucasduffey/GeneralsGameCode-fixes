"""Writes the stand-in cursor: an orange arrow with a dot that blinks. Usage: make-cursor.py <path of the .ani file>"""

import struct
import sys

SIZE = 32
ORANGE, WHITE, CLEAR = 0xFFFF8000, 0xFFFFFFFF, 0


def frame(has_dot):
    def color(x, y):
        if has_dot and 18 <= x < 24 and 18 <= y < 24:
            return WHITE
        return ORANGE if x <= y and x + y < 20 else CLEAR

    pixels = b"".join(struct.pack("<I", color(x, y)) for y in reversed(range(SIZE)) for x in range(SIZE))
    bitmap = struct.pack("<IiiHHIIiiII", 40, SIZE, SIZE * 2, 1, 32, 0, 0, 0, 0, 0, 0) + pixels + bytes(SIZE * 4)
    return struct.pack("<HHHBBBBHHII", 0, 2, 1, SIZE, SIZE, 0, 0, 0, 0, len(bitmap), 22) + bitmap


def chunk(tag, data):
    return tag + struct.pack("<I", len(data)) + data + bytes(len(data) % 2)


# Two images, each for 30/60 seconds.
header = struct.pack("<9I", 36, 2, 2, 0, 0, 0, 0, 30, 1)
frames = b"fram" + chunk(b"icon", frame(False)) + chunk(b"icon", frame(True))
with open(sys.argv[1], "wb") as file:
    file.write(chunk(b"RIFF", b"ACON" + chunk(b"anih", header) + chunk(b"LIST", frames)))
