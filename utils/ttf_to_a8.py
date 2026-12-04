#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 Vasilis Narain
#
# SPDX-License-Identifier: MIT
#
import argparse
import os
from PIL import Image, ImageDraw, ImageFont


def generate_font_header(ttf_path, pixel_size, font_name, out_path):
    font = ImageFont.truetype(ttf_path, pixel_size)
    ascent, descent = font.getmetrics()
    line_height = ascent + descent

    bitmaps = []
    glyphs = []
    current_offset = 0

    for code in range(32, 127):  # Printable ASCII 32..126
        char = chr(code)

        # Get bounding box relative to origin (0, 0) where y=0 is top of ascent
        bbox = font.getbbox(char)
        advance = int(round(font.getlength(char)))

        if bbox is None or (bbox[2] - bbox[0]) <= 0 or (bbox[3] - bbox[1]) <= 0:
            # Whitespace character (e.g., ' ') has no visible pixels
            glyphs.append({
                "code": code,
                "char": char,
                "offset": 0,
                "width": 0,
                "height": 0,
                "x_offset": 0,
                "y_offset": 0,
                "x_advance": advance,
            })
            continue

        x0, y0, x1, y1 = bbox
        w = x1 - x0
        h = y1 - y0

        # Render tightly cropped 8-bit grayscale alpha bitmap
        img = Image.new("L", (w, h), 0)
        draw = ImageDraw.Draw(img)
        draw.text((-x0, -y0), char, font=font, fill=255)

        img = img.transpose(Image.TRANSPOSE)
        pixels = list(img.getdata())
        bitmaps.extend(pixels)

        glyphs.append({
            "code": code,
            "char": char,
            "offset": current_offset,
            "width": w,
            "height": h,
            "x_offset": x0,
            "y_offset": y0,  # Offset from top of line box (y=0)
            "x_advance": advance,
        })
        current_offset += len(pixels)

    # Write C Header File
    guard = f"{font_name.upper()}_H"
    with open(out_path, "w", encoding="utf-8") as f:
        #REUSE-IgnoreStart
        f.write("/*\n * SPDX-FileCopyrightText: 2026  Vasilis Narain\n")
        f.write(" *\n * SPDX-License-Identifier: MIT\n */\n")
        #REUSE-IgnoreEnd 
        f.write(f"#ifndef {guard}\n#define {guard}\n\n")
        f.write("#include <stdint.h>\n\n")

        # Shared struct definitions (guarded so multiple font headers can coexist)
        f.write("#ifndef DMA2D_FONT_TYPES_DEFINED\n")
        f.write("#define DMA2D_FONT_TYPES_DEFINED\n")
        f.write("typedef struct {\n")
        f.write("    uint32_t bitmap_offset;\n")
        f.write("    uint8_t  width;\n")
        f.write("    uint8_t  height;\n")
        f.write("    int8_t   x_offset;\n")
        f.write("    int8_t   y_offset;\n")
        f.write("    uint8_t  x_advance;\n")
        f.write("} dma2d_glyph_t;\n\n")

        f.write("typedef struct {\n")
        f.write("    const uint8_t       *bitmaps;\n")
        f.write("    const dma2d_glyph_t *glyphs;\n")
        f.write("    uint8_t              first_char;\n")
        f.write("    uint8_t              last_char;\n")
        f.write("    uint8_t              line_height;\n")
        f.write("    uint8_t              baseline;\n")
        f.write("} dma2d_font_t;\n")
        f.write("#endif // DMA2D_FONT_TYPES_DEFINED\n\n")

        # Write flat A8 bitmap array
        f.write(f"// Total A8 bitmap size: {len(bitmaps)} bytes\n")
        f.write(f"static const uint8_t {font_name}_bitmaps[{len(bitmaps)}] = {{\n")
        for i in range(0, len(bitmaps), 16):
            chunk = ", ".join(f"0x{b:02X}" for b in bitmaps[i : i + 16])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")

        # Write glyph lookup table
        f.write(f"static const dma2d_glyph_t {font_name}_glyphs[95] = {{\n")
        for g in glyphs:
            safe_char = "backslash" if g["char"] == "\\" else g["char"]
            f.write(
                f"    {{ {g['offset']:5d}, {g['width']:2d}, {g['height']:2d}, "
                f"{g['x_offset']:3d}, {g['y_offset']:3d}, {g['x_advance']:2d} }}, "
                f"// '{safe_char}' (ASCII {g['code']})\n"
            )
        f.write("};\n\n")

        # Write top-level font descriptor
        f.write(f"static const dma2d_font_t {font_name} = {{\n")
        f.write(f"    .bitmaps     = {font_name}_bitmaps,\n")
        f.write(f"    .glyphs      = {font_name}_glyphs,\n")
        f.write("    .first_char  = 32,\n")
        f.write("    .last_char   = 126,\n")
        f.write(f"    .line_height = {line_height},\n")
        f.write(f"    .baseline    = {ascent},\n")
        f.write("};\n\n")
        f.write(f"#endif // {guard}\n")

    print(f"Generated '{out_path}' ({len(bitmaps)} bytes of A8 data, line_height={line_height}px)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Convert TTF to STM32 DMA2D A8 C Header")
    parser.add_argument("ttf", help="Path to .ttf font file")
    parser.add_argument("size", type=int, help="Font pixel size (e.g., 16 or 24)")
    parser.add_argument("--name", default=None, help="C variable prefix (default: font_<size>)")
    parser.add_argument("--out", default=None, help="Output .h file path")
    args = parser.parse_args()

    name = args.name or f"font_{args.size}"
    out = args.out or f"{name}.h"
    generate_font_header(args.ttf, args.size, name, out)
