#!/usr/bin/env python3
"""Inspect and update compat/playability.json.

Examples:
    python3 tools/compat.py find "tetris"
    python3 tools/compat.py set "Tetris (World) (Rev 1)" --status playable \
        --notes "Boots and plays through." --tested-with "a1b2c3d"
    python3 tools/compat.py list
    python3 tools/compat.py remove 18B90172789C87819FE4D606AA7874109BCD8024
"""

from __future__ import annotations

import argparse
import collections
import datetime as _dt
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from compat_common import (  # noqa: E402
    DEFAULT_CARTRIDGES,
    DEFAULT_DATABASE,
    DEFAULT_PLAYABILITY,
    MANUAL_STATUSES,
    SHA1_RE,
    STATUS_ORDER,
    TESTED_STATUSES,
    CompatError,
    load_cartridges,
    load_database,
    load_playability,
    official_entries,
    save_playability,
)


def status_for(entry: dict, records: dict, cartridges: dict) -> str:
    sha1 = entry["sha1"].upper()
    if sha1 in records:
        return records[sha1]["status"]
    cartridge = cartridges.get(sha1)
    if cartridge is not None and not cartridge["supported"]:
        return "unsupported"
    return "untested"


def print_entry(entry: dict, records: dict, cartridges: dict) -> None:
    sha1 = entry["sha1"].upper()
    status = status_for(entry, records, cartridges)
    print(f"{entry['platform']:<3}  {status:<13}  {sha1}  {entry['name']}")


def filter_entries(entries: list[dict], query: str, platform: str) -> list[dict]:
    if platform:
        entries = [entry for entry in entries if entry["platform"].upper() == platform.upper()]
    if not query:
        return entries
    tokens = query.casefold().split()
    result = []
    for entry in entries:
        haystack = " ".join(
            [
                entry.get("name", ""),
                entry.get("title", ""),
                entry.get("publisher", ""),
                entry.get("developer", ""),
                entry.get("genre", ""),
                entry.get("serial", ""),
                entry.get("sha1", ""),
                entry.get("platform", ""),
            ]
        ).casefold()
        if all(token in haystack for token in tokens):
            result.append(entry)
    return result


def resolve_entry(
    args: argparse.Namespace, entries: list[dict]
) -> dict:
    query = args.target.strip()
    platform = (getattr(args, "platform", "") or "").upper()
    candidates = [entry for entry in entries if not platform or entry["platform"] == platform]

    if SHA1_RE.match(query):
        matches = [entry for entry in candidates if entry["sha1"].upper() == query.upper()]
        if len(matches) == 1:
            return matches[0]
        if not matches:
            raise CompatError(
                f"no official entry with SHA-1 {query.upper()}"
                + (f" on platform {platform}" if platform else "")
            )

    exact = [entry for entry in candidates if entry["name"] == query]
    if not exact:
        exact = [entry for entry in candidates if entry["name"].casefold() == query.casefold()]
    if len(exact) == 1:
        return exact[0]
    if len(exact) > 1:
        print(f"error: several official entries are named {query!r}; add --platform:", file=sys.stderr)
        for entry in exact:
            print(f"  {entry['platform']:<3}  {entry['name']}", file=sys.stderr)
        raise SystemExit(1)

    matches = filter_entries(candidates, query, "")
    if len(matches) == 1:
        return matches[0]
    if not matches:
        raise CompatError(f"no official entry matches {query!r}")
    print(
        f"error: {len(matches)} official entries match {query!r}; "
        "use a longer query or the exact No-Intro name:",
        file=sys.stderr,
    )
    for entry in matches[:25]:
        print(f"  {entry['platform']:<3}  {entry['name']}", file=sys.stderr)
    if len(matches) > 25:
        print(f"  ... and {len(matches) - 25} more", file=sys.stderr)
    raise SystemExit(1)


def command_find(args: argparse.Namespace) -> int:
    database = load_database(args.database)
    entries = official_entries(database)
    records = load_playability(args.playability, allow_missing=True)
    cartridges = load_cartridges(args.cartridges_path) if args.cartridges_path.exists() else {}

    query = " ".join(args.query)
    matches = filter_entries(entries, query, args.platform)
    if args.recorded:
        matches = [entry for entry in matches if entry["sha1"].upper() in records]
    if args.status:
        matches = [entry for entry in matches if status_for(entry, records, cartridges) == args.status]
    matches.sort(key=lambda entry: (entry["platform"], entry["title"].casefold(), entry["sha1"]))
    for entry in matches[: args.limit]:
        print_entry(entry, records, cartridges)
    if len(matches) > args.limit:
        print(f"... {len(matches) - args.limit} more (increase --limit)", file=sys.stderr)
    if not matches:
        print("no matching official entries", file=sys.stderr)
        return 1
    return 0


def command_list(args: argparse.Namespace) -> int:
    database = load_database(args.database)
    entries = official_entries(database)
    records = load_playability(args.playability, allow_missing=True)
    by_sha1 = {entry["sha1"].upper(): entry for entry in entries}
    rows = []
    missing = 0
    for sha1, record in records.items():
        entry = by_sha1.get(sha1)
        if entry is None:
            missing += 1
            continue
        rows.append((record["status"], entry["platform"], entry["name"], sha1, record))
    order = {status: index for index, status in enumerate(STATUS_ORDER)}
    rows.sort(key=lambda row: (order.get(row[0], 99), row[1], row[2].casefold()))
    for status, platform, name, sha1, record in rows:
        extra = f"  note: {record['notes']}" if record.get("notes") else ""
        print(f"{platform:<3}  {status:<13}  {sha1}  {name}{extra}")
    if missing:
        print(f"warning: {missing} record(s) reference entries missing from the official set", file=sys.stderr)
    if not rows:
        print("no play-test records yet", file=sys.stderr)
    return 0


def command_set(args: argparse.Namespace) -> int:
    database = load_database(args.database)
    entries = official_entries(database)
    records = load_playability(args.playability, allow_missing=True)
    entry = resolve_entry(args, entries)
    sha1 = entry["sha1"].upper()
    record = dict(records.get(sha1, {}))
    record.setdefault("sha1", sha1)

    if args.status is not None:
        record["status"] = args.status
    elif "status" not in record:
        raise CompatError("new record needs --status")

    for field, value in (
        ("notes", args.notes),
        ("testedWith", args.tested_with),
        ("link", args.link),
    ):
        if value is not None:
            if value:
                record[field] = value
            else:
                record.pop(field, None)
    if args.tested_on is not None:
        if args.tested_on:
            record["testedOn"] = args.tested_on
        else:
            record.pop("testedOn", None)
    elif record.get("status") in TESTED_STATUSES and "testedOn" not in record:
        record["testedOn"] = _dt.date.today().isoformat()

    records[sha1] = record
    save_playability(args.playability, records.values())
    print(f"updated {entry['platform']} {entry['name']} ({sha1})")
    print(f"  status: {record['status']}")
    for key in ("notes", "testedWith", "testedOn", "link"):
        if record.get(key):
            print(f"  {key}: {record[key]}")
    print(f"wrote {args.playability}")
    return 0


def command_remove(args: argparse.Namespace) -> int:
    database = load_database(args.database)
    entries = official_entries(database)
    records = load_playability(args.playability)
    entry = resolve_entry(args, entries)
    sha1 = entry["sha1"].upper()
    if sha1 not in records:
        raise CompatError(f"no play-test record for {entry['name']} ({sha1})")
    del records[sha1]
    save_playability(args.playability, records.values())
    print(f"removed record for {entry['platform']} {entry['name']} ({sha1})")
    return 0


def command_stats(args: argparse.Namespace) -> int:
    database = load_database(args.database)
    entries = official_entries(database)
    records = load_playability(args.playability, allow_missing=True)
    counts = collections.Counter(record["status"] for record in records.values())
    print(f"official entries: {len(entries)}")
    print(f"recorded entries: {len(records)}")
    for status in MANUAL_STATUSES:
        print(f"  {status:<13} {counts.get(status, 0)}")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--database", type=pathlib.Path, default=DEFAULT_DATABASE)
    parser.add_argument("--playability", type=pathlib.Path, default=DEFAULT_PLAYABILITY)
    parser.add_argument("--cartridges", dest="cartridges_path", type=pathlib.Path, default=DEFAULT_CARTRIDGES)
    sub = parser.add_subparsers(dest="command", required=True)

    find = sub.add_parser("find", help="search official entries and show their SHA-1")
    find.add_argument("query", nargs="*", help="search words (title, publisher, serial, SHA-1)")
    find.add_argument("--platform", choices=["GB", "GBC", "gb", "gbc"], default="")
    find.add_argument("--status", choices=STATUS_ORDER, default=None)
    find.add_argument("--recorded", action="store_true", help="only entries with a manual record")
    find.add_argument("--limit", type=int, default=40)
    find.set_defaults(func=command_find)

    listing = sub.add_parser("list", help="list recorded play-test results")
    listing.set_defaults(func=command_list)

    set_cmd = sub.add_parser("set", help="create or update a play-test record")
    set_cmd.add_argument("target", help="exact No-Intro name, unique title query, or SHA-1")
    set_cmd.add_argument("--platform", choices=["GB", "GBC", "gb", "gbc"], default="")
    set_cmd.add_argument("--status", choices=MANUAL_STATUSES, default=None)
    set_cmd.add_argument("--notes", default=None, help="free-form notes (pass '' to clear)")
    set_cmd.add_argument("--tested-with", default=None, help="version or commit tested ('' to clear)")
    set_cmd.add_argument("--tested-on", default=None, help="YYYY-MM-DD ('' to clear)")
    set_cmd.add_argument("--link", default=None, help="issue/PR/video URL ('' to clear)")
    set_cmd.set_defaults(func=command_set)

    remove = sub.add_parser("remove", help="delete a play-test record")
    remove.add_argument("target")
    remove.add_argument("--platform", choices=["GB", "GBC", "gb", "gbc"], default="")
    remove.set_defaults(func=command_remove)

    stats = sub.add_parser("stats", help="count records by status")
    stats.set_defaults(func=command_stats)
    return parser


def main() -> int:
    parser = build_parser()
    args = parser.parse_args()
    try:
        return args.func(args)
    except CompatError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
