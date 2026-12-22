#!/usr/bin/env python3
"""Extract an Xbox 360 disc image (XDVDFS) into a folder.

    python3 tools/extract_xiso.py <image.iso> <game-dir>

The volume descriptor is at sector 32 of the game partition. Partition offsets:
plain XISO, XGD2, XGD3, XGD1. $SystemUpdate is skipped.
"""
import struct
import sys
from pathlib import Path

SECTOR = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"
PARTITIONS = (0, 0xFD90000, 0x2080000, 0x18300000)


def read_at(fh, offset: int, count: int) -> bytes:
    fh.seek(offset)
    data = fh.read(count)
    if len(data) != count:
        raise SystemExit("The disc image ends inside a file.")
    return data


def open_image(path: Path):
    fh = path.open("rb")
    size = path.stat().st_size
    for base in PARTITIONS:
        if base + 0x10000 + SECTOR > size:
            continue
        if read_at(fh, base + 0x10000, len(MAGIC)) == MAGIC:
            return fh, base
    fh.close()
    raise SystemExit("This file is not an Xbox 360 disc image.")


def walk(fh, base: int, sector: int, size: int, prefix: str, files: list, depth: int) -> None:
    if size == 0:
        return
    if depth > 64:
        raise SystemExit("Directory tree is too deep; the image may be damaged.")
    buf = read_at(fh, base + sector * SECTOR, size)
    seen = set()

    def node(offset: int) -> None:
        if offset + 14 > len(buf) or offset in seen:
            return
        seen.add(offset)
        left, right, entry_sector, entry_size, attributes, name_len = struct.unpack_from("<HHIIBB", buf, offset)
        if left == 0xFFFF:
            return
        if offset + 14 + name_len > len(buf):
            return
        name = buf[offset + 14 : offset + 14 + name_len].decode("latin1")
        if left:
            node(left * 4)
        path = name if not prefix else f"{prefix}/{name}"
        if attributes & 0x10:
            walk(fh, base, entry_sector, entry_size, path, files, depth + 1)
        else:
            files.append((path, base + entry_sector * SECTOR, entry_size))
        if right:
            node(right * 4)

    node(0)


def copy_file(fh, offset: int, size: int, dest: Path) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    fh.seek(offset)
    left = size
    with dest.open("wb") as out:
        while left:
            chunk = fh.read(min(left, 4 << 20))
            if not chunk:
                raise SystemExit(f"The disc image ends inside {dest.name}.")
            out.write(chunk)
            left -= len(chunk)


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit("usage: extract_xiso.py <image.iso> <game-dir>")
    iso = Path(sys.argv[1])
    dest = Path(sys.argv[2])
    fh, base = open_image(iso)
    try:
        volume = read_at(fh, base + 0x10000, 28)
        root_sector, root_size = struct.unpack_from("<II", volume, 20)
        files = []
        walk(fh, base, root_sector, root_size, "", files, 0)
        files = [item for item in files if not item[0].lower().startswith("$systemupdate/")]
        if not any(path.lower() == "default.xex" for path, _, _ in files):
            raise SystemExit("The disc image has no default.xex.")
        # default.xex first so a version check can stop before the rest is written.
        files.sort(key=lambda item: item[0].lower() != "default.xex")
        for path, offset, size in files:
            copy_file(fh, offset, size, dest / path)
            print(path, flush=True)
    finally:
        fh.close()


if __name__ == "__main__":
    main()
