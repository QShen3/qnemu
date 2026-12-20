#!/usr/bin/env python3
"""Snapshot cartridge headers for official No-Intro Game Boy / GBC ROMs.

This reads a local ROM collection (read-only) and records only metadata:
cartridge type, mapper, hardware features and CGB/SGB header flags.  No ROM
contents are copied into the output.  Entries are matched to the built-in
No-Intro snapshot by SHA-1 and only official releases are kept.

Supported inputs:
  * .zip archives containing exactly one .gb / .gbc / .sgb file
  * loose .gb / .gbc / .sgb files

Usage:
    python3 tools/scan_cartridge_headers.py Z:/game/GB Z:/game/GBC-clean
    python3 tools/scan_cartridge_headers.py --output compat/cartridge-types.json ROM_DIR...
"""

from __future__ import annotations

import argparse
import collections
import datetime as _dt
import hashlib
import json
import pathlib
import sys
import zipfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from compat_common import (  # noqa: E402
    DEFAULT_CARTRIDGES,
    DEFAULT_DATABASE,
    CompatError,
    load_database,
    official_entries,
    write_text_atomic,
)

ROM_BANK_SIZE = 0x8000
ROM_EXTENSIONS = (".gb", ".gbc", ".sgb")

# Type byte -> (mapper, features, supported) when no special-case heuristic
# applies.  Mirrors GbMbcFactory's dispatch.
TYPE_INFO: dict[int, tuple[str, list[str], bool]] = {
    0x00: ("ROM only", [], True),
    0x01: ("MBC1", [], True),
    0x02: ("MBC1", ["RAM"], True),
    0x03: ("MBC1", ["RAM", "Battery"], True),
    0x05: ("MBC2", ["RAM"], True),
    0x06: ("MBC2", ["RAM", "Battery"], True),
    0x08: ("ROM only", ["RAM"], True),
    0x09: ("ROM only", ["RAM", "Battery"], True),
    0x0B: ("MMM01", [], True),
    0x0C: ("MMM01", ["RAM"], True),
    0x0D: ("MMM01", ["RAM", "Battery"], True),
    0x0F: ("MBC3", ["Battery", "RTC"], True),
    0x10: ("MBC3", ["RAM", "Battery", "RTC"], True),
    0x11: ("MBC3", [], True),
    0x12: ("MBC3", ["RAM"], True),
    0x13: ("MBC3", ["RAM", "Battery"], True),
    0x19: ("MBC5", [], True),
    0x1A: ("MBC5", ["RAM"], True),
    0x1B: ("MBC5", ["RAM", "Battery"], True),
    0x1C: ("MBC5", [], True),
    0x1D: ("MBC5", ["RAM"], True),
    0x1E: ("MBC5", ["RAM", "Battery"], True),
    0x20: ("MBC6", ["RAM", "Flash", "Battery"], True),
    0x22: ("MBC7", ["EEPROM", "Battery", "Tilt"], True),
    0xFC: ("Camera", ["Camera"], False),
    0xFD: ("TAMA5", ["RAM", "Battery", "RTC"], True),
    0xFE: ("HuC3", ["RAM", "Battery", "RTC"], True),
    0xFF: ("HuC1", ["RAM", "Battery"], True),
}

RAM_BANKS_BY_CODE = {0: 0, 1: 1, 2: 1, 3: 4, 4: 16, 5: 8}
MBC1M_LOGO_PREFIX = bytes([0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B])
NINTENDO_LOGO = bytes(
    [
        0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83,
        0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
        0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63,
        0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E,
    ]
)
# The later Mani 4 in 1 carts use an MMM01 menu bank at the end of the ROM
# with an MBC3-type footer header.  Match GbCartridge's signature check.
MANI_MMM01_TITLES = {
    b"BOUKENJIMA2 SET": 0x00,
    b"BUBBLEBOBBLE SET": 0xC6,
    b"GANBARUGA SET": 0x90,
    b"RTYPE 2 SET": 0x32,
}


def header_checksum(data: bytes, offset: int = 0) -> bool:
    checksum = 0
    for address in range(0x134, 0x14D):
        checksum = (checksum - data[offset + address] - 1) & 0xFF
    return data[offset + 0x14D] == checksum


def is_m161(data: bytes, bank_count: int, cart_type: int) -> bool:
    """Match GbMbcFactory::isM161."""
    if bank_count < 4 or bank_count > 16 or bank_count % 2 != 0:
        return False
    if data[0x149] > 0x02 or not header_checksum(data):
        return False
    if data[0x134:0x13E] == b"TETRIS SET":
        return True
    if cart_type != 0x10:
        return False
    second = 2 * ROM_BANK_SIZE
    if second + 0x150 > len(data):
        return False
    if not header_checksum(data, second):
        return False
    second_type = data[second + 0x147]
    return second_type in (0x00, 0x08, 0x09)


def is_mbc1_multicart(data: bytes, bank_count: int) -> bool:
    """Match GbMbcFactory::isMbc1Multicart (Nintendo logo at bank $10)."""
    if bank_count != 64:
        return False
    offset = 0x10 * ROM_BANK_SIZE + 0x104
    return data[offset : offset + len(MBC1M_LOGO_PREFIX)] == MBC1M_LOGO_PREFIX


def is_mmm01_header(data: bytes, offset: int) -> bool:
    """Match GbCartridge's footer/header MMM01 detection."""
    if offset < 0 or offset + 0x150 > len(data):
        return False
    if data[offset + 0x104 : offset + 0x134] != NINTENDO_LOGO:
        return False
    cart_type = data[offset + 0x147]
    if cart_type in (0x0B, 0x0C, 0x0D):
        return True
    if cart_type != 0x11 or not header_checksum(data, offset):
        return False
    title = data[offset + 0x134 : offset + 0x144].split(b"\0", 1)[0]
    return MANI_MMM01_TITLES.get(title) == data[offset + 0x14D]


def find_mmm01_header_offset(data: bytes) -> int | None:
    if len(data) >= 0x8000:
        footer = len(data) - 0x8000
        if is_mmm01_header(data, footer):
            return footer
    if is_mmm01_header(data, 0):
        return 0
    return None


def describe_cartridge(data: bytes) -> dict:
    cart_type = data[0x147]
    bank_count = len(data) // ROM_BANK_SIZE
    mmm01_offset = find_mmm01_header_offset(data)

    if is_m161(data, bank_count, cart_type):
        mapper, features, supported = "M161", [], True
        header_offset = 0
    elif mmm01_offset is not None:
        raw_type = data[mmm01_offset + 0x147]
        if raw_type == 0x11:
            cart_type = 0x0B  # Mani MMM01 menu footer claims MBC3.
            mapper, features, supported = "MMM01", [], True
        else:
            cart_type = raw_type
            mapper, features, supported = TYPE_INFO[raw_type]
        header_offset = mmm01_offset
    elif cart_type in TYPE_INFO:
        mapper, features, supported = TYPE_INFO[cart_type]
        header_offset = 0
        if cart_type in (0x01, 0x02, 0x03) and is_mbc1_multicart(data, bank_count):
            mapper = "MBC1M"
        elif 0x0F <= cart_type <= 0x13:
            ram_banks = RAM_BANKS_BY_CODE.get(data[0x149], 0)
            if ram_banks == 8 or bank_count == 256:
                mapper = "MBC30"
    else:
        mapper, features, supported = f"Unknown (0x{cart_type:02X})", [], False
        header_offset = 0

    cgb_flag = data[header_offset + 0x143]
    if cgb_flag == 0xC0:
        cgb = "cgb-only"
    elif cgb_flag == 0x80:
        cgb = "cgb-compatible"
    else:
        cgb = "dmg"

    return {
        "type": cart_type,
        "mapper": mapper,
        "supported": supported,
        "features": list(features),
        "cgb": cgb,
        "sgb": data[header_offset + 0x146] == 0x03,
    }


def iter_rom_blobs(path: pathlib.Path, errors: list[str]):
    """Yield (source, rom_bytes) for loose ROMs and single-ROM zip archives."""
    if path.is_file():
        if path.suffix.lower() in ROM_EXTENSIONS:
            yield str(path), path.read_bytes()
        elif path.suffix.lower() == ".zip":
            yield from read_zip(path, errors)
        return
    for file_path in sorted(item for item in path.rglob("*") if item.is_file()):
        suffix = file_path.suffix.lower()
        if suffix in ROM_EXTENSIONS:
            yield str(file_path), file_path.read_bytes()
        elif suffix == ".zip":
            yield from read_zip(file_path, errors)


def read_zip(path: pathlib.Path, errors: list[str]):
    try:
        with zipfile.ZipFile(path) as archive:
            names = [
                name
                for name in archive.namelist()
                if not name.endswith("/") and name.lower().endswith(ROM_EXTENSIONS)
            ]
            if len(names) != 1:
                errors.append(f"{path}: expected one ROM entry, found {len(names)}")
                return
            yield str(path), archive.read(names[0])
    except (OSError, zipfile.BadZipFile, RuntimeError) as exc:
        errors.append(f"{path}: {exc}")


def format_snapshot(entries: dict[str, dict], source: str) -> str:
    lines = [
        "{",
        '  "schema": 1,',
        f'  "generated": {json.dumps(_dt.date.today().isoformat())},',
        f'  "source": {json.dumps(source, ensure_ascii=False)},',
        '  "entries": {',
    ]
    ordered = sorted(entries)
    for index, sha1 in enumerate(ordered):
        comma = "," if index + 1 < len(ordered) else ""
        line = json.dumps(entries[sha1], ensure_ascii=False, separators=(",", ":"))
        lines.append(f'    "{sha1}": {line}{comma}')
    lines.extend(["  }", "}"])
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument(
        "rom_paths",
        nargs="+",
        type=pathlib.Path,
        help="ROM folders or files (read-only)",
    )
    parser.add_argument(
        "--database",
        type=pathlib.Path,
        default=DEFAULT_DATABASE,
        help="built-in No-Intro database (default: qnemu/data/romdb.json)",
    )
    parser.add_argument(
        "--output",
        type=pathlib.Path,
        default=DEFAULT_CARTRIDGES,
        help="output snapshot (default: compat/cartridge-types.json)",
    )
    args = parser.parse_args()

    try:
        database = load_database(args.database)
    except CompatError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    official_by_sha1 = {entry["sha1"].upper(): entry for entry in official_entries(database)}
    entries: dict[str, dict] = {}
    mapped_counts: collections.Counter[str] = collections.Counter()
    errors: list[str] = []
    total = 0
    matched = 0
    duplicates = 0

    for rom_path in args.rom_paths:
        if not rom_path.exists():
            print(f"error: ROM path does not exist: {rom_path}", file=sys.stderr)
            return 1
        for source, data in iter_rom_blobs(rom_path, errors):
            total += 1
            if total % 500 == 0:
                print(f"  scanned {total} ROM file(s)...", file=sys.stderr)
            sha1 = hashlib.sha1(data).hexdigest().upper()
            if sha1 not in official_by_sha1:
                continue
            matched += 1
            if sha1 in entries:
                duplicates += 1
                continue
            if len(data) < 0x150:
                errors.append(f"{source}: ROM too small for a cartridge header")
                continue
            info = describe_cartridge(data)
            entries[sha1] = info
            mapped_counts[info["mapper"]] += 1

    if not entries:
        print("error: no official ROMs were matched", file=sys.stderr)
        return 1

    source_label = (
        "Cartridge headers read from local No-Intro ROM files, matched by SHA-1 "
        "(metadata only; no ROM contents stored)"
    )
    text = format_snapshot(entries, source_label)
    write_text_atomic(args.output, text)
    print(
        f"scanned {total} ROM file(s), matched {matched} official file(s), "
        f"snapshot {len(entries)} entr{'y' if len(entries) == 1 else 'ies'}"
        + (f", {duplicates} duplicate(s)" if duplicates else ""),
        file=sys.stderr,
    )
    print(
        "mappers: " + ", ".join(f"{name} {count}" for name, count in mapped_counts.most_common()),
        file=sys.stderr,
    )
    print(
        f"unsupported: {sum(1 for info in entries.values() if not info['supported'])}; "
        f"skipped/unreadable: {len(errors)}",
        file=sys.stderr,
    )
    for message in errors[:10]:
        print(f"  {message}", file=sys.stderr)
    if len(errors) > 10:
        print(f"  ... and {len(errors) - 10} more", file=sys.stderr)
    print(f"wrote {args.output} ({args.output.stat().st_size:,} bytes)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
