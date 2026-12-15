"""Rasterize a small printable ASCII atlas for the static ARM64 renderer."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

print("struct glyph { int offset, width, height, top, advance; };")
for size, bold in [(30, False), (38, False), (44, True), (64, True), (108, True)]:
    path = Path(sys.argv[1]) / ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf")
    font = ImageFont.truetype(str(path), size)
    print(f"static const struct glyph glyphs{size}[] = {{")
    data = bytearray()
    for i in range(32, 127):
        char = chr(i)
        x, y, right, bottom = font.getbbox(char, anchor="ls")
        image = Image.new("L", (right - x, bottom - y))
        ImageDraw.Draw(image).text((-x, -y), char, fill=255, font=font, anchor="ls")
        print("{%d,%d,%d,%d,%d}," % (len(data), image.width, image.height, y, round(font.getlength(char))))
        data.extend(image.tobytes())
    print("};")
    print(f"static const unsigned char alpha{size}[] = {{")
    for pos in range(0, len(data), 40):
        print(",".join(map(str, data[pos:pos+40])) + ",")
    print("};")
