#!/usr/bin/env python3
"""Build the QNEmu GitHub Pages compatibility site.

Inputs:
  * qnemu/data/romdb.json       - built-in No-Intro snapshot
  * compat/playability.json    - hand-recorded play-test results
  * compat/cartridge-types.json - cartridge header metadata (optional)
  * compat/original-titles.json - release-region titles (optional)
  * site/                      - static HTML/CSS/JS

Output:
  * _site/                     - complete static site, including
                                 data/qnemu-compat.json (full dataset),
                                 data/qnemu-compat-index.json (compact index
                                 loaded on page open) and
                                 data/qnemu-compat-hashes.json (hash columns
                                 loaded on demand)

Usage:
    python3 tools/build_compat_site.py
    python3 tools/build_compat_site.py --output _site
"""

from __future__ import annotations

import argparse
import base64
import collections
import datetime as _dt
import json
import pathlib
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from compat_common import (  # noqa: E402
    DEFAULT_CARTRIDGES,
    DEFAULT_DATABASE,
    DEFAULT_ORIGINAL_TITLES,
    DEFAULT_OUTPUT,
    DEFAULT_PLAYABILITY,
    DEFAULT_SITE,
    MANUAL_STATUSES,
    STATUS_DESCRIPTIONS,
    STATUS_LABELS,
    STATUS_ORDER,
    CompatError,
    load_cartridges,
    load_database,
    load_original_titles,
    load_playability,
    official_entries,
    write_json_atomic,
)

BUILD_MARKER = ".qnemu-compat-build"

COMPACT_DATA_VERSION = 3
HASH_DATA_VERSION = 1

# Column order for the compact index file consumed by site/app.js.  Repeated
# strings (and whole cartridge objects) live in dictionaries instead of being
# serialized once per entry.  SHA-1/MD5/CRC32 are deliberately not part of the
# index: they make up most of the bytes, do not compress well, and are only
# needed for the detail dialog, hash deep links and hash searches.
COMPACT_SCHEMA = [
    "name",
    "title",
    "originalTitle",
    "platform",
    "region",
    "languages",
    "languagesInferred",
    "developer",
    "publisher",
    "genre",
    "year",
    "serial",
    "size",
    "cartridge",
    "status",
    "statusSource",
    "notes",
    "testedWith",
    "testedOn",
    "link",
]

DICTIONARY_FIELDS = [
    "platform",
    "region",
    "languages",
    "developer",
    "publisher",
    "genre",
    "serial",
    "notes",
    "testedWith",
    "testedOn",
    "link",
    "cartridge",
    "status",
    "statusSource",
]


def cartridge_signature(cartridge: dict) -> tuple:
    return (
        cartridge["type"],
        cartridge["mapper"],
        cartridge["supported"],
        tuple(cartridge["features"]),
        cartridge["cgb"],
        cartridge["sgb"],
    )


def resolve_cartridges(entries: list[dict], exact: dict[str, dict]) -> dict[str, dict]:
    """Attach exact matches and infer missing variants from the same title."""
    groups: dict[tuple[str, str], list[dict]] = collections.defaultdict(list)
    for entry in entries:
        groups[(entry["platform"], entry.get("title", entry.get("name", "")))].append(entry)

    resolved: dict[str, dict] = {}
    for sha1, cartridge in exact.items():
        info = dict(cartridge)
        info["source"] = "rom"
        resolved[sha1] = info

    for group in groups.values():
        known = [resolved[entry["sha1"].upper()] for entry in group if entry["sha1"].upper() in resolved]
        if not known:
            continue
        signatures = {cartridge_signature(cartridge) for cartridge in known}
        if len(signatures) != 1:
            # Variants disagree (for example regional releases with different
            # mappers); do not guess for the unmatched siblings.
            continue
        reference = known[0]
        for entry in group:
            sha1 = entry["sha1"].upper()
            if sha1 in resolved:
                continue
            cloned = dict(reference)
            cloned["source"] = "inferred"
            resolved[sha1] = cloned
    return resolved


def build_site_data(
    database: dict,
    records: dict[str, dict[str, str]],
    cartridges: dict[str, dict],
    original_titles: dict[str, str] | None = None,
) -> dict:
    entries = official_entries(database)
    original_titles = original_titles or {}
    official_by_sha1 = {entry["sha1"].upper(): entry for entry in entries}
    all_by_sha1 = {
        entry["sha1"].upper(): entry for entry in database["entries"] if isinstance(entry, dict)
    }

    for sha1, record in records.items():
        if sha1 in official_by_sha1:
            continue
        if sha1 in all_by_sha1:
            other = all_by_sha1[sha1]
            raise CompatError(
                f"playability record {sha1} points at {other.get('name')!r}, "
                f"which is not official (status: {other.get('status')})"
            )
        raise CompatError(f"playability record {sha1} is not in the No-Intro snapshot")

    resolved_cartridges = resolve_cartridges(entries, cartridges)
    for sha1 in cartridges:
        if sha1 not in official_by_sha1:
            raise CompatError(
                f"cartridge snapshot entry {sha1} is not an official No-Intro entry; "
                "regenerate compat/cartridge-types.json"
            )
    for sha1 in original_titles:
        if sha1 not in official_by_sha1:
            raise CompatError(
                f"original title entry {sha1} is not an official No-Intro entry; "
                "regenerate compat/original-titles.json"
            )

    built_entries = []
    mapper_source_counts = collections.Counter()
    status_counts = collections.Counter()
    for entry in entries:
        sha1 = entry["sha1"].upper()
        record = records.get(sha1)
        cartridge = resolved_cartridges.get(sha1)
        if cartridge is None:
            mapper_source_counts["unknown"] += 1
        else:
            mapper_source_counts[cartridge["source"]] += 1

        if record is not None:
            status = record["status"]
            status_source = "record"
            notes = record.get("notes", "")
        elif cartridge is not None and not cartridge["supported"]:
            status = "unsupported"
            status_source = "mapper"
            notes = f"{cartridge['mapper']} cartridge hardware is not implemented in QNEmu."
        else:
            status = "untested"
            status_source = "default"
            notes = ""

        status_counts[status] += 1
        built_entries.append(
            {
                "sha1": sha1,
                "name": entry.get("name", ""),
                "title": entry.get("title", entry.get("name", "")),
                "originalTitle": original_titles.get(sha1, ""),
                "platform": entry.get("platform", ""),
                "region": entry.get("region", ""),
                "languages": entry.get("languages", []),
                "languagesInferred": bool(entry.get("languagesInferred", False)),
                "developer": entry.get("developer", ""),
                "publisher": entry.get("publisher", ""),
                "genre": entry.get("genre", ""),
                "year": entry.get("year", 0),
                "serial": entry.get("serial", ""),
                "size": entry.get("size", 0),
                "crc32": entry.get("crc32", ""),
                "md5": entry.get("md5", ""),
                "cartridge": cartridge,
                "status": status,
                "statusSource": status_source,
                "notes": notes,
                "testedWith": record.get("testedWith", "") if record else "",
                "testedOn": record.get("testedOn", "") if record else "",
                "link": record.get("link", "") if record else "",
            }
        )

    platform_counts = collections.Counter(entry["platform"] for entry in built_entries)
    mapper_counts = collections.Counter(
        entry["cartridge"]["mapper"] for entry in built_entries if entry["cartridge"]
    )
    supported_mappers = sorted(
        {
            entry["cartridge"]["mapper"]
            for entry in built_entries
            if entry["cartridge"] and entry["cartridge"]["supported"]
        }
    )
    unsupported_mappers = sorted(
        {
            entry["cartridge"]["mapper"]
            for entry in built_entries
            if entry["cartridge"] and not entry["cartridge"]["supported"]
        }
    )
    total = len(built_entries)
    tested = sum(status_counts[status] for status in ("playable", "minor-issues", "major-issues", "unplayable"))
    return {
        "meta": {
            "generated": _dt.datetime.now(_dt.timezone.utc).replace(microsecond=0).isoformat(),
            "source": database.get("source", ""),
            "sourceUrl": database.get("sourceUrl", ""),
            "sourceCommit": database.get("sourceCommit", ""),
            "sourceLicense": database.get("sourceLicense", ""),
            "sourceLicenseUrl": database.get("sourceLicenseUrl", ""),
            "snapshotGenerated": database.get("generated", ""),
            "datVersions": database.get("datVersions", {}),
            "total": total,
            "platformCounts": dict(sorted(platform_counts.items())),
            "statuses": [
                {
                    "id": status,
                    "label": STATUS_LABELS[status],
                    "description": STATUS_DESCRIPTIONS[status],
                }
                for status in STATUS_ORDER
            ],
            "counts": {
                "status": {status: status_counts.get(status, 0) for status in STATUS_ORDER},
                "tested": tested,
                "records": len(records),
                "mapperSources": {
                    "rom": mapper_source_counts.get("rom", 0),
                    "inferred": mapper_source_counts.get("inferred", 0),
                    "unknown": mapper_source_counts.get("unknown", 0),
                },
                "mapperSupport": {
                    "supportedEntries": sum(
                        1
                        for entry in built_entries
                        if entry["cartridge"] and entry["cartridge"]["supported"]
                    ),
                    "unsupportedEntries": sum(
                        1
                        for entry in built_entries
                        if entry["cartridge"] and not entry["cartridge"]["supported"]
                    ),
                    "supportedMappers": supported_mappers,
                    "unsupportedMappers": unsupported_mappers,
                    "entriesByMapper": dict(
                        sorted(mapper_counts.items(), key=lambda item: (-item[1], item[0]))
                    ),
                },
            },
        },
        "entries": built_entries,
    }


def build_compact_site_data(data: dict) -> tuple[dict, dict]:
    """Encode the site dataset into a compact index plus separate hash columns."""
    entries = data["entries"]
    dictionaries: dict[str, list] = {field: [] for field in DICTIONARY_FIELDS}
    dictionary_indexes: dict[str, dict] = {field: {} for field in DICTIONARY_FIELDS}

    def intern(field: str, value):
        key = tuple(value) if isinstance(value, list) else value
        index = dictionary_indexes[field]
        if key not in index:
            index[key] = len(dictionaries[field])
            dictionaries[field].append(list(value) if isinstance(value, list) else value)
        return index[key]

    def intern_cartridge(cartridge: dict | None) -> int:
        if cartridge is None:
            return -1
        key = json.dumps(cartridge, sort_keys=True, separators=(",", ":"), ensure_ascii=False)
        index = dictionary_indexes["cartridge"]
        if key not in index:
            index[key] = len(dictionaries["cartridge"])
            dictionaries["cartridge"].append(cartridge)
        return index[key]

    rows = []
    for entry in entries:
        rows.append(
            [
                entry.get("name", ""),
                entry.get("title", entry.get("name", "")),
                entry.get("originalTitle", ""),
                intern("platform", entry.get("platform", "")),
                intern("region", entry.get("region", "")),
                intern("languages", list(entry.get("languages") or [])),
                1 if entry.get("languagesInferred") else 0,
                intern("developer", entry.get("developer", "")),
                intern("publisher", entry.get("publisher", "")),
                intern("genre", entry.get("genre", "")),
                int(entry.get("year") or 0),
                intern("serial", entry.get("serial", "")),
                int(entry.get("size") or 0),
                intern_cartridge(entry.get("cartridge")),
                intern("status", entry.get("status", "")),
                intern("statusSource", entry.get("statusSource", "")),
                intern("notes", entry.get("notes", "")),
                intern("testedWith", entry.get("testedWith", "")),
                intern("testedOn", entry.get("testedOn", "")),
                intern("link", entry.get("link", "")),
            ]
        )

    hash_columns: dict[str, list[str]] = {"sha1": [], "md5": [], "crc32": []}
    for entry in entries:
        for field in hash_columns:
            value = entry.get(field, "")
            if value:
                packed = base64.b64encode(bytes.fromhex(value)).decode("ascii").rstrip("=")
                hash_columns[field].append(packed)
            else:
                hash_columns[field].append("")

    compact = {
        "version": COMPACT_DATA_VERSION,
        "meta": data["meta"],
        "schema": COMPACT_SCHEMA,
        "dictionaries": dictionaries,
        "entries": rows,
    }
    hashes = {"version": HASH_DATA_VERSION, **hash_columns}
    return compact, hashes


def copy_site_files(site_dir: pathlib.Path, output_dir: pathlib.Path) -> None:
    if not (site_dir / "index.html").is_file():
        raise CompatError(f"site template is missing index.html: {site_dir}")
    for source in sorted(site_dir.rglob("*")):
        relative = source.relative_to(site_dir)
        if any(part in {"__pycache__", ".DS_Store"} for part in relative.parts):
            continue
        target = output_dir / relative
        if source.is_dir():
            target.mkdir(parents=True, exist_ok=True)
        else:
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)


def prepare_output(output_dir: pathlib.Path) -> None:
    output_dir = output_dir.resolve()
    repo_root = pathlib.Path(__file__).resolve().parents[1].resolve()
    if output_dir == repo_root or output_dir == pathlib.Path(output_dir.anchor):
        raise CompatError(f"refusing to use {output_dir} as the site output directory")
    if output_dir.exists():
        if not output_dir.is_dir():
            raise CompatError(f"output path exists and is not a directory: {output_dir}")
        if any(output_dir.iterdir()):
            if not (output_dir / BUILD_MARKER).is_file():
                raise CompatError(
                    f"output directory {output_dir} is not empty and was not created by this script; "
                    "choose another --output or remove it manually"
                )
            shutil.rmtree(output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)
    (output_dir / BUILD_MARKER).write_text("generated by tools/build_compat_site.py\n", encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--database", type=pathlib.Path, default=DEFAULT_DATABASE)
    parser.add_argument("--playability", type=pathlib.Path, default=DEFAULT_PLAYABILITY)
    parser.add_argument("--cartridges", type=pathlib.Path, default=DEFAULT_CARTRIDGES)
    parser.add_argument("--original-titles", type=pathlib.Path, default=DEFAULT_ORIGINAL_TITLES)
    parser.add_argument("--site", type=pathlib.Path, default=DEFAULT_SITE)
    parser.add_argument("--output", type=pathlib.Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args()

    try:
        database = load_database(args.database)
        records = load_playability(args.playability)
        if args.cartridges.exists():
            cartridges = load_cartridges(args.cartridges)
        else:
            print(f"warning: {args.cartridges} not found; mapper info will be unavailable", file=sys.stderr)
            cartridges = {}
        if args.original_titles.exists():
            original_titles = load_original_titles(args.original_titles)
        else:
            print(
                f"warning: {args.original_titles} not found; original titles will be unavailable",
                file=sys.stderr,
            )
            original_titles = {}
        data = build_site_data(database, records, cartridges, original_titles)
        compact_data, hash_data = build_compact_site_data(data)
        prepare_output(args.output)
        copy_site_files(args.site, args.output)
        write_json_atomic(args.output / "data" / "qnemu-compat.json", data, compact=True)
        write_json_atomic(
            args.output / "data" / "qnemu-compat-index.json", compact_data, compact=True
        )
        write_json_atomic(
            args.output / "data" / "qnemu-compat-hashes.json", hash_data, compact=True
        )
        (args.output / ".nojekyll").write_text("", encoding="utf-8")
    except CompatError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    meta = data["meta"]
    counts = meta["counts"]
    platform = ", ".join(f"{key} {value}" for key, value in meta["platformCounts"].items())
    print(f"built site: {args.output} ({meta['total']} official entries: {platform})", file=sys.stderr)
    print(
        "status counts: "
        + ", ".join(f"{status} {counts['status'][status]}" for status in STATUS_ORDER),
        file=sys.stderr,
    )
    print(
        f"play-test records: {counts['records']} (tested {counts['tested']}); "
        f"cartridge headers: {counts['mapperSources']['rom']} exact, "
        f"{counts['mapperSources']['inferred']} inferred, "
        f"{counts['mapperSources']['unknown']} unknown; "
        f"unsupported mapper entries: {counts['mapperSupport']['unsupportedEntries']}; "
        f"original titles: {len(original_titles)} recorded",
        file=sys.stderr,
    )
    for name in ("qnemu-compat.json", "qnemu-compat-index.json", "qnemu-compat-hashes.json"):
        data_path = args.output / "data" / name
        print(f"data: {data_path} ({data_path.stat().st_size:,} bytes)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
