#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 Vasilis Narain
#
# SPDX-License-Identifier: MIT
#
import argparse
import os
import struct
from PIL import Image
import numpy as np

IMAGE_MAGIC = 0x4d49424b    # KBIM in memory
PALETTE_MAGIC = 0x4c50424b  # KBPL in memory
IMAGE_VERSION = 1 
PALETTE_VERSION = 1

# .kbim format codes. Must match Display_Image_Format in display.h.
FORMAT_ARGB4444 = 0
FORMAT_RGB565 = 1
FORMAT_L8 = 2

COMPRESSION_NONE = 0

def png_palette(img):
    """(r, g, b, a) entries of a mode-"P" image, alpha taken from its tRNS chunk."""
    rgb = img.getpalette()
    n = len(rgb) // 3
    alpha = [255] * n
    t = img.info.get("transparency")
    if isinstance(t, int):
        alpha[t] = 0
    elif isinstance(t, bytes):
        for i, a in enumerate(t[:n]):
            alpha[i] = a
    return [(rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2], alpha[i]) for i in range(n)]


def load_palette(path):
    """Shared palette as a list of (r, g, b, a), in index order."""
    ext = os.path.splitext(path)[1].lower()
    colours = []

    if ext == ".gpl":  # GIMP / Aseprite
        channels = 3
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line.startswith("Channels:"):
                    channels = 4 if "A" in line.split(":", 1)[1] else 3
                    continue
                parts = line.split()
                if len(parts) < channels or not all(p.isdigit() for p in parts[:channels]):
                    continue  # header, Name:, Columns:, comments
                rgba = [int(p) for p in parts[:channels]]
                if channels == 3:
                    rgba.append(255)
                colours.append(tuple(rgba))

    elif ext == ".hex":  # one RRGGBB (or RRGGBBAA) per line
        with open(path, encoding="utf-8") as f:
            for line in f:
                h = line.strip().lstrip("#")
                if not h:
                    continue
                v = int(h, 16)
                if len(h) == 6:
                    colours.append(((v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff, 255))
                elif len(h) == 8:
                    colours.append(((v >> 24) & 0xff, (v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff))
                else:
                    raise SystemExit(f"{path}: bad hex colour '{line.strip()}'")

    elif ext == ".png":  # indexed PNG, or one pixel per colour, row-major
        img = Image.open(path)
        if img.mode == "P":
            colours = png_palette(img)
        else:
            colours = [tuple(px) for px in np.array(img.convert("RGBA")).reshape(-1, 4)]

    else:
        raise SystemExit(f"{path}: palette must be .gpl, .hex or .png")

    if not 1 <= len(colours) <= 256:
        raise SystemExit(f"{path}: palette has {len(colours)} colours, need 1..256")
    return colours


def to_clut(palette, tidx):
    """ARGB8888 (0xAARRGGBB); the transparent index gets alpha 0."""
    clut = [(int(a) << 24) | (int(r) << 16) | (int(g) << 8) | int(b) for r, g, b, a in palette]
    if tidx >= 0:
        clut[tidx] &= 0x00ffffff
    return clut



def quantize(img):
    """Old behaviour: build a palette from this image alone."""
    q = img.convert("RGBA").quantize(colors=256)
    raw = q.getpalette(rawmode="RGBA")
    pal = [tuple(raw[i:i + 4]) for i in range(0, len(raw), 4)]
    return np.array(q, dtype=np.uint8), to_clut(pal, -1)


def map_indexed(img, palette, tidx, path):
    """Indexed PNG (Aseprite Indexed mode)"""
    idx = np.array(img, dtype=np.uint8)
    img_pal = png_palette(img)
    # Indices the PNG marks fully transparent (tRNS) are remapped to tidx
    clear = [i for i, c in enumerate(img_pal) if c[3] == 0] if tidx >= 0 else []
    for i in map(int, np.unique(idx)):
        if i == tidx or i in clear:
            continue
        if i >= len(palette):
            raise SystemExit(f"{path}: uses index {i}, palette only has {len(palette)} colours")
        if i >= len(img_pal) or tuple(img_pal[i][:3]) != tuple(palette[i][:3]):
            got = img_pal[i][:3] if i < len(img_pal) else "nothing"
            raise SystemExit(f"{path}: index {i} is {got} in the image but {palette[i][:3]} in the palette")
    if clear:
        idx = np.where(np.isin(idx, clear), tidx, idx).astype(np.uint8)
    return idx


def map_rgba(img, palette, tidx, path):
    """RGBA image: exact colour lookup. Alpha 0 -> tidx. Unknown colours are an error."""
    px = np.array(img.convert("RGBA"), dtype=np.uint32)
    h, w, _ = px.shape
    packed = ((px[..., 0] << 24) | (px[..., 1] << 16) | (px[..., 2] << 8) | px[..., 3]).ravel()

    lookup = {}
    for i, (r, g, b, a) in enumerate(palette):
        if i != tidx:  # never map an opaque pixel to the transparent slot
            lookup.setdefault((int(r) << 24) | (int(g) << 16) | (int(b) << 8) | int(a), i)

    uniq, inverse = np.unique(packed, return_inverse=True)
    mapped = np.empty(len(uniq), dtype=np.uint8)
    missing = []
    for j, c in enumerate(map(int, uniq)):
        if c & 0xff == 0 and tidx >= 0:
            mapped[j] = tidx
        elif c in lookup:
            mapped[j] = lookup[c]
        else:
            missing.append(c)

    if missing:
        first = int(np.flatnonzero(packed == missing[0])[0])
        cols = ", ".join(f"#{c:08x}" for c in missing[:8])
        raise SystemExit(f"{path}: {len(missing)} colour(s) not in palette (RRGGBBAA): {cols}"
                         f" - first at x={first % w}, y={first // w}")
    return mapped[inverse.ravel()].reshape(h, w)


def write_preamble(f, name):
    #REUSE-IgnoreStart
    f.write("/*\n * SPDX-FileCopyrightText: 2026  Vasilis Narain\n")
    f.write(" *\n * SPDX-License-Identifier: MIT\n */\n")
    #REUSE-IgnoreEnd
    f.write(f"#ifndef {name.upper()}_H\n#define {name.upper()}_H\n\n#include <stdint.h>\n\n")


def write_array(f, ctype, cname, values):
    f.write(f"static const {ctype} {cname}[] = {{\n")
    f.write(", ".join(f"0x{int(v):x}u" for v in values))
    f.write("};\n\n")


def write_image(indices, clut, out_base, name, header):
    """Pixels are stored column-major (x * height + y) to match the transposed framebuffer."""
    h, w = indices.shape
    flat = indices.astype(np.uint8).T.flatten()

    if header:
        with open(out_base + ".h", "w", encoding="utf-8") as f:
            write_preamble(f, name)
            f.write(f"#define {name.upper()}_WIDTH {w}\n")
            f.write(f"#define {name.upper()}_HEIGHT {h}\n\n")
            if clut is not None:  # only when the palette was extracted from this image
                write_array(f, "uint32_t", f"{name}_clut", clut)
            write_array(f, "uint8_t", f"{name}_data", flat)
            f.write(f"#endif // {name.upper()}_H\n")

    with open(out_base + ".kbim", "wb") as f:
        f.write(struct.pack("<6I", IMAGE_MAGIC, IMAGE_VERSION, w, h, FORMAT_L8, COMPRESSION_NONE))
        f.write(flat.tobytes())


def write_palette(clut, out_base, name, header):
    if header:
        with open(out_base + ".h", "w", encoding="utf-8") as f:
            write_preamble(f, name)
            f.write(f"#define {name.upper()}_SIZE {len(clut)}\n\n")
            write_array(f, "uint32_t", f"{name}_clut", clut)
            f.write(f"#endif // {name.upper()}_H\n")

    with open(out_base + ".kbpal", "wb") as f:
        f.write(struct.pack("<3I", PALETTE_MAGIC, PALETTE_VERSION, len(clut)))
        f.write(struct.pack(f"<{len(clut)}I", *clut))



if __name__ == "__main__":
    p = argparse.ArgumentParser(
        description="Convert an image to DMA2D L8 (.kbim, column-major), optionally with a C header.",
        epilog="Image only: writes <OUT>.kbim + <OUT>.kbpal (palette extracted from the image). "
               "Image + --palette: writes <OUT>.kbim, indexed into the shared palette. "
               "--palette only: converts the shared palette to <OUT>.kbpal.")
    p.add_argument("img", nargs="?", help="Path to image file")
    p.add_argument("--out", default=None,
                   help="Output base path, extension ignored. Default: <name> with an image, "
                        "else the palette's file name")
    p.add_argument("--name", default=None, help="C variable prefix (default: base name of --out)")
    p.add_argument("--header", "--generate-header", action="store_true",
                   help="Also write <OUT>.h")
    p.add_argument("--palette", help="Shared palette (.gpl, .hex, .png). Omit to extract one per image")
    p.add_argument("--transparent-index", default="append",
                   help="Palette index used for transparent pixels: 'append' adds a transparent "
                        "entry after the last colour (default), N uses existing index N, -1 for none")
    args = p.parse_args()

    if args.img is None and not args.palette:
        p.error("nothing to do: give an image, --palette, or both")

    if args.out:
        out = os.path.splitext(args.out)[0]
    elif args.img:
        out = args.name or "test"
    else:
        out = os.path.splitext(os.path.basename(args.palette))[0]
    name = args.name or os.path.basename(out)

    palette = None
    tidx = -1
    if args.palette:
        palette = load_palette(args.palette)
        if args.transparent_index == "append":
            if len(palette) >= 256:
                p.error("palette already has 256 colours, no room to append a transparent entry; "
                        "pass --transparent-index N or -1")
            palette.append((0, 0, 0, 0))
            tidx = len(palette) - 1
        else:
            try:
                tidx = int(args.transparent_index)
            except ValueError:
                p.error("--transparent-index must be 'append' or an integer")
            if not -1 <= tidx < len(palette):
                p.error(f"--transparent-index must be 'append' or -1..{len(palette) - 1}")
        if args.img is None:  # palette-only conversion
            write_palette(to_clut(palette, tidx), out, name, args.header)

    if args.img:
        img = Image.open(args.img)
        if palette is None:
            indices, clut = quantize(img)
            # the image .h already carries <name>_clut, so no separate palette .h
            write_palette(clut, out, name, header=False)
        elif img.mode == "P":
            indices, clut = map_indexed(img, palette, tidx, args.img), None
        else:
            indices, clut = map_rgba(img, palette, tidx, args.img), None
        write_image(indices, clut, out, name, args.header)
