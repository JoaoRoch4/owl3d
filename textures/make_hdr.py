#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""An HDRI's .exr made the .hdr the app reads (environment.h), and smaller.

    pip install OpenEXR numpy
    ./make_hdr.py place_2k.exr place.hdr [--width 1024]

The light is summed, not picked, so the sun keeps all of its own.
"""

import argparse
from pathlib import Path

import numpy as np
import OpenEXR


def read(path: Path) -> np.ndarray:
    """The picture's light: rows, columns, red green blue."""
    channels = OpenEXR.File(str(path)).channels()
    whole = channels.get("RGB") or channels.get("RGBA")
    pixels = (whole.pixels[..., :3] if whole
              else np.dstack([channels[name].pixels for name in "RGB"]))
    return np.clip(np.nan_to_num(pixels.astype(np.float32)), 0, None)


def shrink(light: np.ndarray, width: int) -> np.ndarray:
    """Means of whole blocks, down to width."""
    by = light.shape[1] // width
    if light.shape[1] != 2 * light.shape[0] or by * width != light.shape[1]:
        raise SystemExit(f"{light.shape[1]}x{light.shape[0]}: the picture must "
                         f"be 2:1 and a whole number of times {width} wide")
    return light.reshape(width // 2, by, width, by, 3).mean((1, 3))


def runs(line: bytes) -> bytes:
    """One channel of a row, run-length encoded (Radiance's way)."""
    out = bytearray()
    at = 0
    while at < len(line):
        end = at
        while end < len(line) and line[end] == line[at] and end - at < 127:
            end += 1
        if end - at >= 4:
            out += bytes((128 + end - at, line[at]))
            at = end
            continue
        start = at
        while at < len(line) and at - start < 128 and (
                line[at:at + 4] != line[at:at + 1] * 4):
            at += 1
        out += bytes((at - start,)) + line[start:at]
    return bytes(out)


def rgbe(light: np.ndarray) -> np.ndarray:
    """Three channels and the exponent they share."""
    most = light.max(2)
    _, exponent = np.frexp(most)
    scale = np.where(most > 1e-32, np.ldexp(256.0, -exponent), 0)
    out = np.zeros((*most.shape, 4), np.uint8)
    out[..., :3] = np.clip(light * scale[..., None], 0, 255)
    out[..., 3] = np.where(most > 1e-32, exponent + 128, 0)
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("exr", type=Path)
    parser.add_argument("hdr", type=Path)
    parser.add_argument("--width", type=int, default=1024)
    options = parser.parse_args()
    texels = rgbe(shrink(read(options.exr), options.width))
    height, width = texels.shape[:2]
    out = bytearray(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n"
                    + f"-Y {height} +X {width}\n".encode())
    for row in texels:
        out += bytes((2, 2, width >> 8, width & 255))
        for channel in range(4):
            out += runs(row[:, channel].tobytes())
    options.hdr.write_bytes(out)
    print(f"{options.hdr}: {width}x{height}, {len(out) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
