"""Inspect the shipping artwork without opening a desktop or importing a codec."""

import hashlib
import struct
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FILM = ROOT / "assets" / "duet.gly"
COLS, ROWS = 320, 120
CELLS = COLS * ROWS
TILE_BYTES = 6 * 9 * 4


class FilmTest(unittest.TestCase):
    def test_artwork_is_the_black_edition(self):
        self.assertTrue(FILM.is_file(), "Missing embedded ASCII film")
        self.assertEqual(
            hashlib.sha256(FILM.read_bytes()).hexdigest(),
            "74f453b4fd5b9a265e1cf4090a9d6f9b128a94c0891e5edadff84b4bb1b393e3",
        )

    def test_frames(self):
        self.assertTrue(FILM.is_file(), "Missing embedded ASCII film")
        data = FILM.read_bytes()
        magic, tiles, count = struct.unpack_from("<4sII", data)
        self.assertEqual((magic, count), (b"GLY1", 600))
        self.assertTrue(0 < tiles < 65536)
        pos = 12
        lit = []
        warm = []
        for _ in range(tiles):
            tile = data[pos : pos + TILE_BYTES]
            self.assertEqual(tile[3::4], b"\xff" * 54)
            lit.append(any(tile[i::4] != bytes(54) for i in range(3)))
            warm.append(sum(tile[2::4]) > sum(tile[0::4]))
            pos += TILE_BYTES
        grid = bytearray(CELLS * 2)
        bright = [0, 0, 0]
        frames = set()
        for frame in range(count):
            (changes,) = struct.unpack_from("<I", data, pos)
            pos += 4
            self.assertTrue(0 < changes <= CELLS)
            if frame % 300 == 0:
                self.assertEqual(changes, CELLS)
            previous = -1
            for _ in range(changes):
                cell, glyph = struct.unpack_from("<HH", data, pos)
                pos += 4
                self.assertLess(previous, cell)
                self.assertLess(cell, CELLS)
                self.assertLess(glyph, tiles)
                previous = cell
                y, x = divmod(cell, COLS)
                if lit[glyph] and 128 <= x < 194:
                    self.assertEqual(warm[glyph], frame >= 300, (frame, "emblem"))
                if lit[glyph]:
                    self.assertTrue(48 <= y < 76, (frame, "background", x, y))
                    self.assertFalse(
                        118 <= x < 139 or 183 <= x < 205, (frame, "gap", x, y)
                    )
                area = 0 if x < 128 else 1 if x < 194 else 2
                if frame:
                    (old,) = struct.unpack_from("<H", grid, cell * 2)
                    bright[area] -= lit[old]
                bright[area] += lit[glyph]
                struct.pack_into("<H", grid, cell * 2, glyph)
            self.assertGreater(min(bright), 100, "Missing hand or center")
            frames.add(hashlib.sha256(grid).digest())
        self.assertEqual(len(frames), count)
        self.assertEqual(pos, len(data))


if __name__ == "__main__":
    unittest.main()
