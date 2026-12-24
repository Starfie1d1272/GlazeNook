# /// script
# requires-python = ">=3.10"
# dependencies = ["resvg-py==0.6.0", "pillow==13.0.0"]
# ///
"""Run with uv run tools/render-brand.py from native-rebuild."""
from io import BytesIO
from pathlib import Path
from xml.etree import ElementTree as ET

import resvg_py
from PIL import Image

root = Path(__file__).resolve().parents[1]
source = (root / "ui/assets/glimm.svg").read_text()
sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]


def raster(svg, size):
    png = resvg_py.svg_to_bytes(svg_string=svg, width=size * 4, height=size * 4)
    return Image.open(BytesIO(png)).resize((size, size), Image.Resampling.LANCZOS)


frames = [raster(source, size) for size in sizes]
frames[-1].save(root / "packaging/glimm.ico", sizes=[im.size for im in frames],
                append_images=frames[:-1])

# The island uses the same silhouette in white, without the background tile.
assets = root / "platform/windows/dynamic_island/assets"
ET.register_namespace("", "http://www.w3.org/2000/svg")
mark = ET.fromstring(source).find(".//*[@id='mark']")
for path in mark:
    for attr in ("stroke", "fill"):
        if path.get(attr, "none") != "none":
            path.set(attr, "#fff")
white = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="32 28 200 200">\n' + ET.tostring(mark, encoding="unicode") + '</svg>\n'
(assets / "lume-mark-white.svg").write_text(white)
raster(white, 256).save(assets / "lume-mark-white.png")

preview = Image.new("RGB", (840, 248))
for start, background in [(0, "#f1f5fa"), (420, "#090f21")]:
    preview.paste(background, (start, 0, start + 420, 248))
    for x, size in [(28, 184), (242, 64), (328, 32), (380, 16)]:
        icon = raster(source, size)
        preview.paste(icon, (start + x, 124 - size // 2), icon)
preview.save(root.parent / "showcase/glimm.png")
