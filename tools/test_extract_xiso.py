"""Synthetic XDVDFS image: the extractor must recover default.xex and data/."""
import hashlib
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

SECTOR = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"
TOOL = Path(__file__).with_name("extract_xiso.py")


def put_entry(buf: bytearray, offset: int, sector: int, size: int, attributes: int, name: bytes) -> None:
    struct.pack_into("<HHIIBB", buf, offset, 0, 0, sector, size, attributes, len(name))
    buf[offset + 14 : offset + 14 + len(name)] = name


def make_iso(path: Path, files: dict[str, bytes]) -> None:
    # sector 32: volume descriptor. sector 33: root. files follow from sector 34.
    image = bytearray(SECTOR * (34 + len(files) + 2))
    root = bytearray(SECTOR)
    sector = 34
    offset = 0
    previous = None
    for name, data in files.items():
        raw = name.encode("ascii")
        put_entry(root, offset, sector, len(data), 0, raw)
        if previous is not None:
            # right child, in 4-byte units
            struct.pack_into("<H", root, previous + 2, offset // 4)
        previous = offset
        start = sector * SECTOR
        image[start : start + len(data)] = data
        sector += (len(data) + SECTOR - 1) // SECTOR
        offset += 32
    image[33 * SECTOR : 34 * SECTOR] = root
    desc = 32 * SECTOR
    image[desc : desc + len(MAGIC)] = MAGIC
    struct.pack_into("<II", image, desc + 20, 33, len(root))
    path.write_bytes(image)


def main() -> None:
    xex = b"XEX2-test-payload"
    blob = b"language-pack"
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        iso = root / "game.iso"
        out = root / "game"
        make_iso(iso, {"default.xex": xex, "readme.txt": blob})
        if not TOOL.is_file():
            raise SystemExit("extract_xiso.py is missing")
        subprocess.check_call([sys.executable, str(TOOL), str(iso), str(out)])
        got = (out / "default.xex").read_bytes()
        if got != xex:
            raise SystemExit("default.xex mismatch")
        if (out / "readme.txt").read_bytes() != blob:
            raise SystemExit("readme.txt mismatch")
        digest = hashlib.sha256(got).hexdigest()
        if len(digest) != 64:
            raise SystemExit("hash failed")
    print("extract_xiso self-check ok")


if __name__ == "__main__":
    main()
