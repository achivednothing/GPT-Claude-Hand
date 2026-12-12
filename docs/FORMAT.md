# Inside GPT & Claude Hand

`assets/duet.gly` is the rendered artwork, not a video container. The player reads it from Windows resource 101. Nothing is downloaded or decoded by a media player.

## GLY1 byte layout

All numbers are unsigned and little-endian. There is no padding. Dimensions and playback rate are fixed in the player: 320 columns × 120 rows of 6 × 9 pixels, at 30 frames per second.

| Offset | Type | Meaning |
| ---: | --- | --- |
| 0 | 4 bytes | ASCII `GLY1` |
| 4 | `u32` | Number of tiles, from 1 to 65,535 |
| 8 | `u32` | Frame count, 600 in this version |
| 12 | `tile_count × 216` bytes | Tile atlas: 54 top-down BGRA pixels per tile, alpha 255 |
| after atlas | `frame_count` records | A keyframe every 300 frames, with deltas in between |

A frame begins with a `u32` count followed by that many `(u16 cell, u16 tile)` pairs. Cell numbers increase strictly within the frame. Both indices start at zero. A cell maps to pixel coordinates `x = (cell % 320) × 6`, `y = (cell // 320) × 9`.

Each keyframe (records 0 and 300) paints all 38,400 cells. Subsequent records leave unlisted cells untouched. A change back to an empty cell is an explicit reference to the black tile. Restart at the matching keyframe when looping or switching clips. Reject out-of-range indices, incomplete records, repeated cells and trailing bytes.

## Playback clock

Each clip contains 300 frames at 30 fps. Both play twice, so only 600 frames are stored for a 1,200-frame cycle. The frame number comes from elapsed time, not the number of paints.

| Time | Stored frames | Emblem |
| --- | --- | --- |
| 00:00–00:20 | 0–299, twice | GPT |
| 00:20–00:40 | 300–599, twice | Claude |

At exactly 00:40 the cycle starts again at frame 0. No transition frame is inserted. The `/claude` shortcut always starts at frame 300 and loops the second clip.

## Why it works for this shot

The center turns while most of the canvas stays black. This edition uses 1,940 tiles. Excluding keyframes, an average frame changes about 727 cells, or 1.89% of the grid. The film occupies 2,468,432 bytes. The player updates those cells in memory and presents the full image with GDI at a fixed origin. Other display sizes use a centered, aspect-preserving fit.

## Authoring

The Windows build uses the finished film. To experiment with the copper shading, use [`tools/render.py`](../tools/render.py) on Windows with Python 3.13 and Consolas Bold. The renderer takes the hands and the horizontal bounds of each pose from the bundled film. It projects the [starburst outline](../NOTICE.md) at a constant height, lights the front and sides, and quantizes the result to colored glyphs. It then compacts the palette and writes a new film.

```powershell
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install numpy pillow
.\.venv\Scripts\python.exe tools\render.py .\experiment.gly
```

The tool refuses to overwrite an existing file. The renderer preserves the first clip and generates the second. Changes in the font or rasterizer can affect the output; the tests pin the exact release artwork.
