#!/usr/bin/env python3
"""Writes the stand-in map for two players: gentle hills, a cliff, and a few tanks on each side of it.

Usage: make-map.py <output .map file>

The game reads the format in WorldHeightMap.cpp, SidesList.cpp and DataChunk.cpp.
"""

import math
import struct
import sys

SIZE = 130      # Cells of the playable area on each side. One cell is 10 units wide.
BORDER = 10     # Cells around it.
TOTAL = SIZE + 2 * BORDER

# Numbers from Scripts.h.
CONDITION_TRUE = 3
PLAYER_HUNT = 96
PARAMETER_SIDE = 11


class Chunks:
    """A tree of named chunks. The names are stored once, in a table at the start of the file."""

    def __init__(self):
        self.names = {}

    def name_id(self, name):
        return self.names.setdefault(name, len(self.names) + 1)

    def chunk(self, name, version, data):
        return struct.pack("<IHi", self.name_id(name), version, len(data)) + data

    def dictionary(self, values):
        data = struct.pack("<H", len(values))
        for key, value in values.items():
            kind, value_data = {
                bool: lambda: (0, struct.pack("<b", value)),
                int: lambda: (1, struct.pack("<i", value)),
                float: lambda: (2, struct.pack("<f", value)),
                bytes: lambda: (3, string(value.decode("ascii"))),
                str: lambda: (4, struct.pack("<H", len(value)) + value.encode("utf-16-le")),
            }[type(value)]()
            data += struct.pack("<i", self.name_id(key) << 8 | kind) + value_data
        return data

    def file(self, chunks):
        table = b"CkMp" + struct.pack("<i", len(self.names))
        for name, number in self.names.items():
            table += struct.pack("<B", len(name)) + name.encode("ascii") + struct.pack("<I", number)
        return table + b"".join(chunks)


def string(text):
    return struct.pack("<H", len(text)) + text.encode("ascii")


def height(x, y):
    """The height of a corner of a cell, in steps of 0.625 units."""
    hills = 6 * math.sin(x * 0.21) * math.cos(y * 0.17) + 4 * math.sin((x + y) * 0.09)
    # A plateau with steep sides stands between the players. They have to drive around it.
    plateau = 60 if abs(x - TOTAL / 2) < 5 and abs(y - TOTAL / 2) < 12 else 0
    return round(32 + hills + plateau)


def write_map(path):
    chunks = Chunks()
    cells = TOTAL * TOTAL

    height_data = struct.pack("<iiiiiii", TOTAL, TOTAL, BORDER, 1, SIZE, SIZE, cells)
    height_data += bytes(height(x, y) for y in range(TOTAL) for x in range(TOTAL))

    def is_cliff(x, y):
        corners = [height(x + i, y + j) for i in range(2) for j in range(2)]
        return max(corners) - min(corners) > 15

    # One texture of 2 x 2 tiles covers everything. A tile number counts quarters of a tile.
    blend_data = struct.pack("<i", cells)
    blend_data += b"".join(struct.pack("<h", (x // 2 % 2 + y // 2 % 2 * 2) * 4 + x % 2 + y % 2 * 2)
                           for y in range(TOTAL) for x in range(TOTAL))
    blend_data += bytes(cells * 2 * 3)      # No blends and no cliff texture coordinates.
    for y in range(TOTAL):
        bits = [x < TOTAL - 1 and y < TOTAL - 1 and is_cliff(x, y) for x in range(TOTAL)]
        blend_data += bytes(sum(bit << i for i, bit in enumerate(bits[x:x + 8])) for x in range(0, TOTAL, 8))
    blend_data += struct.pack("<iiii", 4, 1, 1, 1)
    blend_data += struct.pack("<iiii", 0, 4, 2, 0) + string("StandInGround")
    blend_data += struct.pack("<ii", 0, 0)

    def side(name, faction):
        return chunks.dictionary({
            "playerName": name, "playerIsHuman": False, "playerDisplayName": name.decode("ascii"),
            "playerFaction": faction, "playerAllies": b"", "playerEnemies": b"",
        }) + struct.pack("<i", 0)

    def team(owner):
        return chunks.dictionary({"teamName": b"team" + owner, "teamOwner": owner, "teamIsSingleton": True})

    # The computer players take their scripts from the sides whose names start with Skirmish.
    sides = [(b"", b""), (b"PlyrCivilian", b"FactionCivilian"),
             (b"SkirmishStandInRed", b"FactionStandInRed"), (b"SkirmishStandInBlue", b"FactionStandInBlue")]
    sides_data = struct.pack("<i", len(sides)) + b"".join(side(*it) for it in sides)
    sides_data += struct.pack("<i", len(sides)) + b"".join(team(name) for name, _ in sides)

    # The only script of the computer players: at the start of the match, look for the enemy and attack.
    def key(name, kind):
        return struct.pack("<i", chunks.name_id(name) << 8 | kind)

    condition = struct.pack("<i", CONDITION_TRUE) + key("CONDITION_TRUE", 3) + struct.pack("<i", 0)
    action = struct.pack("<i", PLAYER_HUNT) + key("PLAYER_HUNT", 3) + struct.pack("<i", 1)
    action += struct.pack("<iif", PARAMETER_SIDE, 0, 0) + string("<This Player>")
    script = string("Attack") + string("") * 3 + bytes([1, 1, 1, 1, 1, 0]) + struct.pack("<i", 0)
    script += chunks.chunk("OrCondition", 1, chunks.chunk("Condition", 4, condition))
    script += chunks.chunk("ScriptAction", 2, action)
    scripts = [chunks.chunk("Script", 2, script) if name.startswith(b"Skirmish") else b"" for name, _ in sides]
    sides_data += chunks.chunk("PlayerScriptsList", 1, b"".join(chunks.chunk("ScriptList", 1, it) for it in scripts))

    def thing(x, y, name, values):
        return chunks.chunk("Object", 3, struct.pack("<ffffi", x, y, 0, 0, 0) + string(name) + chunks.dictionary(values))

    places = {
        b"Player_1_Start": (SIZE * 2.5, SIZE * 5),
        b"Player_2_Start": (SIZE * 7.5, SIZE * 5),
        b"InitialCameraPosition": (SIZE * 5, SIZE * 5),
    }
    objects = b"".join(
        thing(x, y, "*Waypoints/Waypoint", {"waypointID": i + 1, "waypointName": name, "originalOwner": b"team"})
        for i, (name, (x, y)) in enumerate(places.items()))

    data = [
        chunks.chunk("HeightMapData", 4, height_data),
        chunks.chunk("BlendTileData", 8, blend_data),
        chunks.chunk("WorldInfo", 1, chunks.dictionary({"weather": 0})),
        chunks.chunk("SidesList", 3, sides_data),
        chunks.chunk("ObjectsList", 3, objects),
        chunks.chunk("PolygonTriggers", 4, struct.pack("<i", 0)),
    ]
    with open(path, "wb") as file:
        file.write(chunks.file(data))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    write_map(sys.argv[1])
