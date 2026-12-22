#!/usr/bin/env python3
"""Install or remove the Brazilian Portuguese text in an extracted game folder.

    python3 tools/apply_ptbr.py <game-dir> <recomp-dir> <pt-br.json.gz> on|off
"""
import gzip
import hashlib
import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "translation"))
from babel import Babel, write_babel

SLOTS = (("en-uk", False), ("ru-ru", True))
FONTS = ("gui_large.bft", "gui_normal.bft", "gui_small.bft")


def stamp_of(book: Path, data_hash: str) -> str:
    digest = hashlib.sha256(book.read_bytes()).hexdigest()[:16].upper()
    return f"{digest} {data_hash}"


def apply_fonts(game: Path, store: Path, enabled: bool) -> None:
    ru = game / "data" / "language" / "ru-ru" / "fonts"
    en = game / "data" / "language" / "en-uk" / "fonts"
    backup = store / "ru-ru_fonts.original"
    if not ru.is_dir():
        return
    for name in FONTS:
        target = ru / name
        source = en / name
        saved = backup / name
        if enabled:
            if not source.is_file() or not target.is_file():
                continue
            if source.read_bytes() == target.read_bytes():
                continue
            backup.mkdir(parents=True, exist_ok=True)
            if not saved.exists():
                shutil.copy2(target, saved)
            shutil.copy2(source, target)
        elif saved.is_file():
            shutil.copy2(saved, target)


def build_book(original: Path, dest: Path, ids: dict, texts: list) -> int:
    babel = Babel(str(original))
    replaced = {}
    for i, (eid, _, _) in enumerate(babel.entries):
        key = ids.get(f"{eid:08X}")
        if key is None:
            continue
        text = texts[key]
        if text is None:
            continue
        raw = babel.raw_text(i)
        nulls = len(raw) - len(raw.rstrip("\x00"))
        replaced[eid] = text + "\x00" * nulls
    write_babel(babel, replaced, str(dest))
    return len(replaced)


def main() -> None:
    if len(sys.argv) != 5 or sys.argv[4] not in ("on", "off"):
        raise SystemExit("usage: apply_ptbr.py <game-dir> <recomp-dir> <pt-br.json.gz> on|off")
    game = Path(sys.argv[1])
    store = Path(sys.argv[2]) / "translation"
    payload = Path(sys.argv[3])
    enabled = sys.argv[4] == "on"
    raw = payload.read_bytes()
    data_hash = hashlib.sha256(raw).hexdigest()[:16].upper()
    data = json.loads(gzip.decompress(raw))
    ids, texts = data["ids"], data["texts"]
    store.mkdir(parents=True, exist_ok=True)
    for lang, fonts in SLOTS:
        book = game / "data" / "language" / lang / "text" / "book.babel"
        if not book.is_file():
            continue
        backup = store / f"{lang}_book.babel.original"
        marker = store / f"pt-br.{lang}.stamp"
        installed = marker.is_file() and marker.read_text().strip() == stamp_of(book, data_hash)
        if enabled:
            if fonts:
                apply_fonts(game, store, True)
            if installed:
                continue
            if not backup.exists():
                shutil.copy2(book, backup)
            temp = book.with_suffix(".babel.new")
            count = build_book(backup, temp, ids, texts)
            temp.replace(book)
            marker.write_text(stamp_of(book, data_hash))
            print(f"Brazilian Portuguese translation installed in {lang} ({count} strings).")
        elif installed or marker.exists():
            if fonts:
                apply_fonts(game, store, False)
            if backup.is_file():
                shutil.copy2(backup, book)
            marker.unlink(missing_ok=True)
            print(f"Brazilian Portuguese translation removed from {lang}.")


if __name__ == "__main__":
    main()
