"""Draw what the Linux build has no system service for: pc/include/pc_linux_assets.h, with the
letters of the notices (pc_overlay.c) and the window icon (pc_os_posix.c).

usage: python3 pc/tools/make_linux_assets.py   (needs Pillow and the Ubuntu fonts; the header is
kept in the repository)
"""
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "pc", "include", "pc_linux_assets.h")
FONT = "/usr/share/fonts/truetype/ubuntu/UbuntuSans[wdth,wght].ttf"
EM = 40
ICON = 64


def array(name, data):
    rows = [",".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
    return f"static const unsigned char {name}[{len(data)}] = {{\n" + ",\n".join(rows) + "\n};\n"


def main():
    font = ImageFont.truetype(FONT, EM)
    font.set_variation_by_axes([100, 600] if font.get_variation_axes()[0]["name"] == b"Width" else [600, 100])
    ascent, descent = font.getmetrics()
    glyphs, pixels = [], []

    for c in range(32, 127):
        ch = chr(c)
        x0, y0, x1, y1 = font.getbbox(ch)
        w, h = max(x1 - x0, 0), max(y1 - y0, 0)
        glyphs.append(f"    {{ {len(pixels)}, {w}, {h}, {x0}, {y0}, {font.getlength(ch):.2f}f }},")
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=font, fill=255)
            pixels += im.tobytes()

    icon = Image.open(os.path.join(ROOT, "pc", "res", "recvx.ico"))
    icon.size = (ICON, ICON)
    icon = icon.convert("RGBA")

    with open(OUT, "w", newline="\n") as f:
        f.write("/* made by pc/tools/make_linux_assets.py: the letters of the notices (Ubuntu Sans, 8-bit\n"
                " * coverage) and the window icon (RGBA) */\n#pragma once\n\n")
        f.write(f"#define PC_FONT_EM {EM}\n#define PC_FONT_HEIGHT {ascent + descent}\n#define PC_ICON_SIZE {ICON}\n\n")
        f.write("typedef struct { int offset, w, h, x, y; float advance; } PcGlyph;\n\n")
        f.write("#ifdef PC_WANT_FONT\n/* characters 32 to 126 */\nstatic const PcGlyph pc_font_glyphs[95] = {\n")
        f.write("\n".join(glyphs) + "\n};\n" + array("pc_font_pixels", pixels) + "#endif\n\n")
        f.write("#ifdef PC_WANT_ICON\n" + array("pc_icon_pixels", icon.tobytes()) + "#endif\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
