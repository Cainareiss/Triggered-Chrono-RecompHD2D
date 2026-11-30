#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the two PS5 launcher backgrounds. Requires Pillow and ispc_texcomp.

Artwork: background-zeal.png, generated for this fan project, not game data.
The native kit requires 3840x2160, BC7_UNORM, DX10, one mip and one image.
"""
from pathlib import Path
import argparse
import struct

from PIL import Image, ImageOps
import ispc_texcomp


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("output", type=Path)
    args = ap.parse_args()
    source = Path(__file__).with_name("background-zeal.png")
    with Image.open(source) as im:
        rgba = ImageOps.fit(im.convert("RGBA"), (3840, 2160),
                            method=Image.Resampling.LANCZOS)
    surface = ispc_texcomp.RGBASurface(rgba.tobytes(), 3840, 2160)
    payload = ispc_texcomp.compress_blocks_bc7(
        surface, ispc_texcomp.BC7EncSettings.from_profile("fast"))
    assert len(payload) == 3840 * 2160
    header = bytearray(148)
    header[:4] = b"DDS "
    struct.pack_into("<7I", header, 4, 124, 0x81007, 2160, 3840,
                     len(payload), 0, 1)
    struct.pack_into("<II4s", header, 76, 32, 4, b"DX10")
    struct.pack_into("<I", header, 108, 0x1000)
    struct.pack_into("<5I", header, 128, 98, 3, 0, 1, 0)
    data = header + payload
    args.output.mkdir(parents=True, exist_ok=True)
    for name in ("pic0.dds", "pic1.dds"):
        path = args.output / name
        path.write_bytes(data)
        print(f"{path}: 3840x2160 BC7_UNORM, {len(data)} bytes")


if __name__ == "__main__":
    main()
