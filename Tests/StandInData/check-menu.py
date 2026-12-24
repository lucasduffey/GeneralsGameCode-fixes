#!/usr/bin/env python3
"""Checks that a picture of the screen shows the main menu of the stand-in data.

Usage: check-menu.py <24 or 32 bit BMP file>

The colors come from Window/Menus/MainMenu.wnd. Screens change colors a little, and some show several pixels for one,
so this compares how much of the picture the buttons take up with how much the background does.
"""

import collections
import struct
import sys

BACKGROUND = (24, 40, 72)
BUTTON = (40, 72, 120)
TOLERANCE = 14  # For each channel. Less than half of the distance between the two colors in blue.

# Six buttons of 200x30 pixels, in a menu of 800x600 pixels with a panel of 220x250.
EXPECTED_RATIO = 6 * 200 * 30 / (800 * 600 - 220 * 250)


def read_colors(path):
    with open(path, "rb") as file:
        data = file.read()
    start, _, width, height, _, bits = struct.unpack_from("<IIiiHH", data, 10)
    if data[:2] != b"BM" or bits not in (24, 32):
        sys.exit("FAILED: The picture is not a BMP file with 24 or 32 bits")
    size = bits // 8
    pitch = (width * size + 3) // 4 * 4
    colors = collections.Counter()
    for row in range(abs(height)):
        line = data[start + row * pitch:start + row * pitch + width * size]
        colors.update(zip(line[2::size], line[1::size], line[0::size]))
    return width, abs(height), colors


def count_near(colors, wanted):
    return sum(count for color, count in colors.items() if all(abs(a - b) <= TOLERANCE for a, b in zip(color, wanted)))


width, height, colors = read_colors(sys.argv[1])
background = count_near(colors, BACKGROUND)
button = count_near(colors, BUTTON)
ratio = button / background if background else 0
print(f"Picture: {width}x{height}, background: {background} pixels, buttons: {button} pixels")
print("Most frequent colors:", ", ".join(f"{color} {count}" for color, count in colors.most_common(8)))
print(f"Buttons to background: {ratio:.3f}, expected about {EXPECTED_RATIO:.3f}")

if background < 100000 or not 0.6 * EXPECTED_RATIO < ratio < 1.3 * EXPECTED_RATIO:
    sys.exit("FAILED: The picture does not show the main menu")
print("PASSED: The picture shows the main menu")
