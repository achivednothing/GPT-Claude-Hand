"""Read the built PE as data. Do not start a screen saver in CI."""

import sys
from pathlib import Path

FILM = Path(__file__).resolve().parents[1] / "assets" / "duet.gly"


def main(path: Path) -> None:
    image = path.read_bytes()
    if image[:2] != b"MZ" or path.suffix.lower() != ".scr":
        raise SystemExit("Expected a Windows .scr executable")
    if image.count(FILM.read_bytes()) != 1:
        raise SystemExit("The executable must embed exactly one byte-identical film")
    print(f"{path.name}: {len(image):,} bytes, embedded duet.gly verified")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
