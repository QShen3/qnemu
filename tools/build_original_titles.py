#!/usr/bin/env python3
"""Snapshot original release-region titles for official Game Boy / GBC ROMs.

Game titles in No-Intro are written in English (or romanized).  This script
matches official entries from QNEmu's built-in database against GameDataBase's
per-release CSV snapshots by SHA-1 and region, and records the title printed on
the original release in that region (for example the Japanese box title or a
German/French localized title).  The output is committed so the site build stays
offline and reproducible.

GameDataBase: https://github.com/PigSaint/GameDataBase (CC BY 4.0)

Usage:
    python3 tools/build_original_titles.py
    python3 tools/build_original_titles.py --csv-dir /path/to/GameDataBase
    python3 tools/build_original_titles.py --output compat/original-titles.json
"""

from __future__ import annotations

import argparse
import collections
import csv
import datetime as _dt
import difflib
import json
import pathlib
import re
import sys
import time
import unicodedata
import urllib.request

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from compat_common import (  # noqa: E402
    DEFAULT_DATABASE,
    DEFAULT_ORIGINAL_TITLES,
    CompatError,
    load_database,
    official_entries,
    write_text_atomic,
)

SOURCE_NAME = "GameDataBase"
SOURCE_URL = "https://github.com/PigSaint/GameDataBase"
SOURCE_COMMIT = "771e409849f4b47f06561b3891d9b4a7b8466fc7"
SOURCE_LICENSE = "CC BY 4.0"
SOURCE_LICENSE_URL = "https://creativecommons.org/licenses/by/4.0/"

CSV_FILES = {
    "GB": "console_nintendo_gameboy.csv",
    "GBC": "console_nintendo_gameboycolor.csv",
}

CJK_RANGES = "\u3040-\u30ff\u3400-\u9fff\uac00-\ud7af"
NON_TITLE_CHARS = re.compile(rf"[^0-9a-z{CJK_RANGES}]+")
LANG_TAG = re.compile(r"#lang:([a-z:]+)")


def fetch(url: str) -> bytes:
    last_error: Exception | None = None
    for attempt in range(3):
        print(f"  GET {url} (attempt {attempt + 1}/3)", file=sys.stderr)
        try:
            request = urllib.request.Request(
                url, headers={"User-Agent": "qnemu-original-titles-builder/1"}
            )
            with urllib.request.urlopen(request, timeout=120) as response:
                return response.read()
        except (OSError, TimeoutError) as error:
            last_error = error
            if attempt < 2:
                time.sleep(1 + attempt)
    raise SystemExit(f"failed to fetch {url}: {last_error}")


def csv_url(filename: str) -> str:
    return (
        f"https://raw.githubusercontent.com/PigSaint/GameDataBase/"
        f"{SOURCE_COMMIT}/{filename}"
    )


def load_csv_rows(csv_dir: pathlib.Path | None) -> list[dict[str, str]]:
    rows: list[dict[str, str]] = []
    for platform, filename in CSV_FILES.items():
        if csv_dir is not None:
            path = csv_dir / filename
            if not path.exists():
                raise SystemExit(f"missing CSV: {path}")
            data = path.read_bytes()
        else:
            data = fetch(csv_url(filename))
        text = data.decode("utf-8-sig")
        platform_rows = list(csv.DictReader(text.splitlines()))
        for row in platform_rows:
            row["_platform"] = platform
        rows.extend(platform_rows)
    return rows


def region_tokens(value: str) -> set[str]:
    tokens: set[str] = set()
    for token in re.split(r"[,/]", value or ""):
        token = token.strip().casefold()
        if token == "south korea":
            token = "korea"
        if token:
            tokens.add(token)
    return tokens


def language_tokens(tags: str) -> set[str]:
    match = LANG_TAG.search(tags or "")
    return set(match.group(1).split(":")) if match else set()


def title_key(value: str) -> str:
    """Normalize a title for loose comparisons (case, accents, punctuation)."""
    text = unicodedata.normalize("NFKD", value or "")
    text = "".join(char for char in text if not unicodedata.combining(char)).lower()
    text = text.replace("&", "and")
    return NON_TITLE_CHARS.sub("", text)


def exact_title(row: dict[str, str]) -> str:
    """Return the release-region title, resolving GameDataBase's '=' shorthand."""
    value = (row.get("Title (exact)") or "").strip()
    if not value or value == "=":
        value = (row.get("Title") or "").strip()
    if not value or value == "=":
        return ""
    return value


def similarity(left: str, right: str) -> float:
    if not left or not right:
        return 0.0
    return difflib.SequenceMatcher(None, left, right).ratio()


def candidate_score(entry: dict, row: dict[str, str]) -> float:
    entry_regions = region_tokens(entry.get("region", ""))
    row_regions = region_tokens(row.get("Region", ""))
    if row_regions and row_regions == entry_regions:
        score = 1000.0
    elif row_regions and row_regions <= entry_regions:
        score = 400.0 + 20.0 * len(row_regions)
    elif row_regions & entry_regions:
        score = 200.0 + 20.0 * len(row_regions & entry_regions)
    else:
        score = 0.0

    entry_languages = {str(language).lower() for language in entry.get("languages") or []}
    score += 5.0 * len(entry_languages & language_tokens(row.get("Tags", "")))

    base_key = title_key(entry.get("title") or entry.get("name", ""))
    score += 100.0 * similarity(base_key, title_key(exact_title(row)))
    score += 10.0 * similarity(base_key, title_key(row.get("Title", "")))
    return score


def choose_row(
    entry: dict, rows: list[dict[str, str]]
) -> tuple[dict[str, str], str] | None:
    if not rows:
        return None
    scored = sorted(
        enumerate(rows),
        key=lambda item: (-candidate_score(entry, item[1]), item[0]),
    )
    best = scored[0][1]
    title = exact_title(best)
    if not title:
        return None
    return best, title


def format_snapshot(entries: dict[str, str]) -> str:
    lines = [
        "{",
        '  "schema": 1,',
        f'  "generated": {json.dumps(_dt.date.today().isoformat())},',
        f'  "source": {json.dumps(SOURCE_NAME, ensure_ascii=False)},',
        f'  "sourceUrl": {json.dumps(SOURCE_URL, ensure_ascii=False)},',
        f'  "sourceCommit": {json.dumps(SOURCE_COMMIT, ensure_ascii=False)},',
        f'  "sourceLicense": {json.dumps(SOURCE_LICENSE, ensure_ascii=False)},',
        f'  "sourceLicenseUrl": {json.dumps(SOURCE_LICENSE_URL, ensure_ascii=False)},',
        '  "entries": {',
    ]
    ordered = sorted(entries)
    for index, sha1 in enumerate(ordered):
        comma = "," if index + 1 < len(ordered) else ""
        value = json.dumps(entries[sha1], ensure_ascii=False)
        lines.append(f'    "{sha1}": {value}{comma}')
    lines.extend(["  }", "}"])
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument(
        "--database",
        type=pathlib.Path,
        default=DEFAULT_DATABASE,
        help="built-in No-Intro database (default: qnemu/data/romdb.json)",
    )
    parser.add_argument(
        "--csv-dir",
        type=pathlib.Path,
        help="read GameDataBase CSV files from this directory instead of downloading",
    )
    parser.add_argument(
        "--output",
        type=pathlib.Path,
        default=DEFAULT_ORIGINAL_TITLES,
        help="output snapshot (default: compat/original-titles.json)",
    )
    args = parser.parse_args()

    try:
        database = load_database(args.database)
        entries = official_entries(database)
        rows = load_csv_rows(args.csv_dir)
    except CompatError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    rows_by_release: dict[tuple[str, str], list[dict[str, str]]] = collections.defaultdict(list)
    for row in rows:
        sha1 = (row.get("SHA1") or "").strip().upper()
        if sha1:
            rows_by_release[(row["_platform"], sha1)].append(row)

    titles: dict[str, str] = {}
    matched = 0
    differing = 0
    missing_by_region: collections.Counter[str] = collections.Counter()
    for entry in entries:
        platform = entry["platform"]
        sha1 = entry["sha1"].upper()
        chosen = choose_row(entry, rows_by_release.get((platform, sha1), []))
        if chosen is None:
            missing_by_region[entry.get("region", "")] += 1
            continue
        matched += 1
        title = chosen[1]
        titles[sha1] = title
        base = entry.get("title") or entry.get("name", "")
        if title_key(title) != title_key(base):
            differing += 1

    if not titles:
        print("error: no official entries matched GameDataBase", file=sys.stderr)
        return 1

    text = format_snapshot(titles)
    write_text_atomic(args.output, text)
    print(
        f"official entries: {len(entries)}; matched: {matched}; "
        f"original titles recorded: {len(titles)} ({differing} differ from the No-Intro title)",
        file=sys.stderr,
    )
    if missing_by_region:
        missing = ", ".join(
            f"{region or 'Unknown'} {count}"
            for region, count in missing_by_region.most_common()
        )
        print(f"unmatched entries: {sum(missing_by_region.values())} ({missing})", file=sys.stderr)
    print(f"wrote {args.output} ({args.output.stat().st_size:,} bytes)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
