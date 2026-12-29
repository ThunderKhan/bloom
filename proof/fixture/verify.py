"""Validate the raw test stimulus independently of the capture implementation."""

import argparse
from pathlib import Path
from struct import unpack
import subprocess

STRIDE = 5936
COUNT = 270


def require(condition, message):
    if not condition:
        raise ValueError(message)


def validate(raw):
    require(len(raw) == COUNT * STRIDE, "wrong stream length")
    white = bytes([255])
    # Each row alternates a dark/light four-pixel pair, reversed every four rows.
    row = (bytes([32]) * 4 + bytes([224]) * 4) * 8
    board = (row * 4 + row[::-1] * 4) * 4 + row * 4
    patches = {"pause": b"\xff\x00\x00", "flash": b"\xff\xff\xff", "live": b"\x00\x00\xff"}
    audio = bytearray()
    for index in range(COUNT):
        start = index * STRIDE
        record = raw[start:start + STRIDE]
        # Wall seconds [12,15) are red. At wall second 16, flash white.
        if index in range(60, 150):
            kind, plane = "pause", bytes([127]) * 2304
        elif index == 180:
            kind, plane = "flash", white * 2304
        else:
            kind, plane = "live", board
        bits = f"{index:09b}"[::-1]
        stripe = b"".join((white if bit == "1" else b"\0") * 4 for bit in bits)
        expected = bytearray(plane)
        for offset in (0, 64, 128, 192):
            expected[offset:offset + 36] = stripe
        require(record[:2304] == expected, f"screen at tick {index}")
        require(record[2304:2736] == patches[kind] * 144, f"camera at tick {index}")
        audio.extend(record[2736:])

    samples = unpack("<432000h", audio)
    require(samples[:96000] == (0,) * 96000, "preroll sound")
    require(samples[96000:240000] == (1234,) * 144000, "pause sentinel")
    require(samples[240000:288000] == (0,) * 48000, "early tone")
    period = (8192,) * 24 + (-8192,) * 24
    require(samples[288000:292800] == period * 100, "tone phase or length")
    require(samples[292800:] == (0,) * 139200, "late tone")


def negative_controls(raw):
    for offset, reason in [(0, "screen"), (150 * STRIDE + 2304, "camera"),
                           (60 * STRIDE + 2736, "pause sentinel"),
                           (181 * STRIDE + 2736, "tone"), (-1, "late tone")]:
        damaged = bytearray(raw)
        damaged[offset] ^= 1
        try:
            validate(damaged)
        except ValueError as exc:
            require(str(exc).startswith(reason), f"unexpected diagnostic {exc}")
        else:
            raise AssertionError(f"accepted damaged {reason}")
    try:
        validate(raw[:-1])
    except ValueError as exc:
        require(str(exc) == "wrong stream length", "unexpected truncation diagnostic")
    else:
        raise AssertionError("accepted truncated stream")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    args = parser.parse_args()
    command = [args.executable.resolve()]
    first = subprocess.check_output(command, timeout=30)
    validate(first)
    require(first == subprocess.check_output(command, timeout=30), "changed across runs")
    negative_controls(first)
    print("PASS 270 wall frames, 432000 samples, repeatability and 6 corruption controls")
