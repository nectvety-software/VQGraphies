"""Convert a binary PPM (P6) to PNG for the gallery."""

import sys
from PIL import Image

if len(sys.argv) != 3:
    raise SystemExit("usage: ppm_to_png.py in.ppm out.png")

Image.open(sys.argv[1]).save(sys.argv[2])
print(f"wrote {sys.argv[2]}")
