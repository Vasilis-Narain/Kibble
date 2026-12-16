#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 Vasilis Narain
#
# SPDX-License-Identifier: MIT
#
import argparse
import os
from PIL import Image
import  numpy as np

magic = 0x4d49424b # KBIM in memory
version = 1

def image_to_l8(path, out_path, name):
    img = Image.open(path).convert("RGBA")
    w, h = img.size

    
    quantized = img.quantize(colors=256)
    indeces = np.array(quantized, dtype=np.uint8) #l8
    
    raw_palette = quantized.getpalette(rawmode="RGBA")
    num_entries = len(raw_palette) // 4
    
    # ARGB8888: 0xAARRGGBB
    clut = []
    for i in range(num_entries):
        r, g, b, a = raw_palette[i * 4 : i*4 + 4]
        argb8888 = (a << 24) | (r << 16) | (g << 8) | b
        clut.append(argb8888)

    with open(out_path, "w", encoding="utf-8") as f:
        #REUSE-IgnoreStart
        f.write("/*\n * SPDX-FileCopyrightText: 2026  Vasilis Narain\n")
        f.write(" *\n * SPDX-License-Identifier: MIT\n */\n")
        #REUSE-IgnoreEnd 
        f.write(f"#ifndef {name.upper()}_H\n#define {name.upper()}_H\n\n")

        f.write(f"#include <stdint.h>\n\n")

        f.write(f"#define {name.upper()}_WIDTH {w}\n")
        f.write(f"#define {name.upper()}_HEIGHT {h}\n\n")
       

        #write clut
        f.write(f"const uint32_t {name}_clut[] = {{\n")
        f.write(", ".join(str(hex(clut[i])) + 'u' for i in range(len(clut))))
        f.write("};\n\n")

        #write data
        flat = indeces.flatten()
        f.write(f"const uint8_t {name}_data[] = {{\n")
        f.write(", ".join(str(hex(flat[i])) + 'u' for i in range(len(flat))))
        f.write("};\n\n")

        f.write(f"#endif // {name.upper()}_H")

    with open(name + ".kbim", 'wb') as f:
        f.write((magic).to_bytes(4, "little"))
        f.write((version).to_bytes(4, "little"))
        f.write((w).to_bytes(4, "little"))
        f.write((h).to_bytes(4, "little"))
        f.write(flat.astype('<i4').tobytes())

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Convert Image to STM32 DMA2D L8 C Header")
    parser.add_argument("img", help="Path to image file")
    parser.add_argument("--out", default=None, help="Output .h file path")
    parser.add_argument("--name", default=None, help="C variable prefix")
    args = parser.parse_args()

    name = args.name or f"test"
    out = args.out or f"{name}.h"
    image_to_l8(args.img, out, name)
