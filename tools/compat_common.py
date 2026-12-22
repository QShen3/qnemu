#!/usr/bin/env python3
"""Shared helpers for the QNEmu compatibility tracker and its Pages site.

The helper is intentionally stdlib-only so the build works on a bare
GitHub Actions runner (and on Windows without extra packages).
"""

from __future__ import annotations

import datetime as _dt
import json
import os
import pathlib
import re
import tempfile
from typing import Any, Iterable

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DEFAULT_DATABASE = REPO_ROOT / "qnemu" / "data" / "romdb.json"
DEFAULT_PLAYABILITY = REPO_ROOT / "compat" / "playability.json"
DEFAULT_CARTRIDGES = REPO_ROOT / "compat" / "cartridge-types.json"
DEFAULT_ORIGINAL_TITLES = REPO_ROOT / "compat" / "original-titles.json"
DEFAULT_SITE = REPO_ROOT / "site"
DEFAULT_OUTPUT = REPO_ROOT / "_site"

# Display order on the site and in summaries.
STATUS_ORDER = [
    "playable",
    "minor-issues",
    "major-issues",
    "unplayable",
    "unsupported",
    "untested",
]

STATUS_LABELS = {
    "playable": "Playable",
    "minor-issues": "Minor issues",
    "major-issues": "Major issues",
    "unplayable": "Unplayable",
    "unsupported": "Unsupported mapper",
    "untested": "Untested",
}

STATUS_DESCRIPTIONS = {
    "playable": "Boots and plays through normally.",
    "minor-issues": "Playable, with minor glitches or missing optional features.",
    "major-issues": "Boots, but significant parts are broken or missing.",
    "unplayable": "Does not boot or cannot be used.",
    "unsupported": "Cartridge hardware is not implemented by QNEmu (detected from the mapper).",
    "untested": "No play-test has been recorded yet.",
}

# Statuses that can be written to compat/playability.json.  "unsupported" is
# derived automatically from the cartridge mapper, never hand-authored.
MANUAL_STATUSES = ("playable", "minor-issues", "major-issues", "unplayable", "untested")
TESTED_STATUSES = ("playable", "minor-issues", "major-issues", "unplayable")

SHA1_RE = re.compile(r"^[0-9A-Fa-f]{40}$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")

RECORD_FIELDS = ("sha1", "status", "notes", "testedWith", "testedOn", "link")
CARTRIDGE_FIELDS = ("type", "mapper", "supported", "features", "cgb", "sgb")
CGB_MODES = ("dmg", "cgb-compatible", "cgb-only")


class CompatError(ValueError):
    """A user-facing validation or data error."""


def read_json(path: pathlib.Path, label: str) -> Any:
    path = pathlib.Path(path)
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as exc:
        raise CompatError(f"cannot read {label} ({path}): {exc.strerror or exc}") from exc
    try:
        return json.loads(text)
    except json.JSONDecodeError as exc:
        raise CompatError(f"invalid JSON in {label} ({path}): {exc}") from exc


def write_json_atomic(path: pathlib.Path, data: Any, *, compact: bool = False) -> None:
    """Write UTF-8 JSON with LF newlines and atomically replace the target."""
    path = pathlib.Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if compact:
        text = json.dumps(data, ensure_ascii=False, separators=(",", ":")) + "\n"
    else:
        text = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    with tempfile.NamedTemporaryFile(
        "w",
        encoding="utf-8",
        newline="\n",
        dir=path.parent,
        prefix=path.name + ".",
        delete=False,
    ) as handle:
        handle.write(text)
        temporary = pathlib.Path(handle.name)
    os.replace(temporary, path)


def write_text_atomic(path: pathlib.Path, text: str) -> None:
    path = pathlib.Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(
        "w",
        encoding="utf-8",
        newline="\n",
        dir=path.parent,
        prefix=path.name + ".",
        delete=False,
    ) as handle:
        handle.write(text)
        temporary = pathlib.Path(handle.name)
    os.replace(temporary, path)


def normalize_sha1(value: Any, context: str) -> str:
    if not isinstance(value, str) or not SHA1_RE.match(value):
        raise CompatError(f"{context}: expected a 40-character hex SHA-1, got {value!r}")
    return value.upper()


def load_database(path: pathlib.Path = DEFAULT_DATABASE) -> dict[str, Any]:
    database = read_json(pathlib.Path(path), "game database")
    if not isinstance(database, dict):
        raise CompatError("game database: top-level value must be an object")
    entries = database.get("entries")
    if not isinstance(entries, list) or not entries:
        raise CompatError("game database: 'entries' must be a non-empty array")
    return database


def official_entries(database: dict[str, Any]) -> list[dict[str, Any]]:
    return [
        entry
        for entry in database["entries"]
        if isinstance(entry, dict) and entry.get("status") == "official"
    ]


def _validate_optional_string(record: dict[str, Any], key: str, context: str) -> None:
    value = record.get(key)
    if value is None:
        return
    if not isinstance(value, str):
        raise CompatError(f"{context}: '{key}' must be a string")


def normalize_record(raw: Any, context: str) -> dict[str, str]:
    if not isinstance(raw, dict):
        raise CompatError(f"{context}: must be an object")
    unknown = sorted(set(raw) - set(RECORD_FIELDS))
    if unknown:
        raise CompatError(f"{context}: unknown field(s): {', '.join(unknown)}")
    sha1 = normalize_sha1(raw.get("sha1"), context)
    context = f"playability data entry {sha1}"
    status = raw.get("status")
    if status not in MANUAL_STATUSES:
        if status == "unsupported":
            raise CompatError(
                f"{context}: 'unsupported' is derived from the cartridge mapper; "
                f"use one of {', '.join(MANUAL_STATUSES)}"
            )
        raise CompatError(
            f"{context}: invalid status {status!r} "
            f"(expected one of {', '.join(MANUAL_STATUSES)})"
        )
    record: dict[str, str] = {"sha1": sha1, "status": status}
    for key in ("notes", "testedWith", "testedOn", "link"):
        _validate_optional_string(raw, key, context)
        value = raw.get(key, "")
        if value:
            record[key] = value
    tested_on = record.get("testedOn", "")
    if tested_on:
        if not DATE_RE.match(tested_on):
            raise CompatError(f"{context}: 'testedOn' must be YYYY-MM-DD, got {tested_on!r}")
        try:
            _dt.date.fromisoformat(tested_on)
        except ValueError as exc:
            raise CompatError(f"{context}: 'testedOn' is not a real date: {tested_on!r}") from exc
    link = record.get("link", "")
    if link and not link.startswith(("https://", "http://")):
        raise CompatError(f"{context}: 'link' must start with http:// or https://")
    return record


def load_playability(
    path: pathlib.Path = DEFAULT_PLAYABILITY, *, allow_missing: bool = False
) -> dict[str, dict[str, str]]:
    """Load and validate compat/playability.json, keyed by uppercase SHA-1."""
    path = pathlib.Path(path)
    if allow_missing and not path.exists():
        return {}
    document = read_json(path, "playability data")
    if not isinstance(document, dict):
        raise CompatError("playability data: top-level value must be an object")
    if document.get("schema") != 1:
        raise CompatError("playability data: unsupported schema (expected 1)")
    entries = document.get("entries")
    if not isinstance(entries, list):
        raise CompatError("playability data: 'entries' must be an array")

    records: dict[str, dict[str, str]] = {}
    for index, raw in enumerate(entries):
        context = f"playability data entry #{index + 1}"
        record = normalize_record(raw, context)
        sha1 = record["sha1"]
        if sha1 in records:
            raise CompatError(f"playability data entry {sha1}: duplicate SHA-1")
        records[sha1] = record
    return records


def save_playability(path: pathlib.Path, records: Iterable[dict[str, Any]]) -> None:
    ordered = [
        normalize_record(record, f"playability record {index + 1}")
        for index, record in enumerate(records)
    ]
    ordered.sort(key=lambda item: item["sha1"])
    write_json_atomic(pathlib.Path(path), {"schema": 1, "entries": ordered})


def load_cartridges(path: pathlib.Path = DEFAULT_CARTRIDGES) -> dict[str, dict[str, Any]]:
    """Load compat/cartridge-types.json, keyed by uppercase SHA-1."""
    document = read_json(pathlib.Path(path), "cartridge type data")
    if not isinstance(document, dict):
        raise CompatError("cartridge type data: top-level value must be an object")
    if document.get("schema") != 1:
        raise CompatError("cartridge type data: unsupported schema (expected 1)")
    entries = document.get("entries")
    if not isinstance(entries, dict):
        raise CompatError("cartridge type data: 'entries' must be an object")
    result: dict[str, dict[str, Any]] = {}
    for raw_sha, raw in entries.items():
        sha1 = normalize_sha1(raw_sha, "cartridge type data key")
        context = f"cartridge type data entry {sha1}"
        if not isinstance(raw, dict):
            raise CompatError(f"{context}: must be an object")
        unknown = sorted(set(raw) - set(CARTRIDGE_FIELDS))
        if unknown:
            raise CompatError(f"{context}: unknown field(s): {', '.join(unknown)}")
        cart_type = raw.get("type")
        if not isinstance(cart_type, int) or not 0 <= cart_type <= 0xFF:
            raise CompatError(f"{context}: 'type' must be a byte (0-255)")
        mapper = raw.get("mapper")
        if not isinstance(mapper, str) or not mapper:
            raise CompatError(f"{context}: 'mapper' must be a non-empty string")
        supported = raw.get("supported")
        if not isinstance(supported, bool):
            raise CompatError(f"{context}: 'supported' must be true or false")
        features = raw.get("features")
        if not isinstance(features, list) or not all(isinstance(item, str) for item in features):
            raise CompatError(f"{context}: 'features' must be an array of strings")
        cgb = raw.get("cgb")
        if cgb not in CGB_MODES:
            raise CompatError(f"{context}: 'cgb' must be one of {', '.join(CGB_MODES)}")
        sgb = raw.get("sgb")
        if not isinstance(sgb, bool):
            raise CompatError(f"{context}: 'sgb' must be true or false")
        result[sha1] = {
            "type": cart_type,
            "mapper": mapper,
            "supported": supported,
            "features": list(features),
            "cgb": cgb,
            "sgb": sgb,
        }
    return result


def load_original_titles(
    path: pathlib.Path = DEFAULT_ORIGINAL_TITLES, *, allow_missing: bool = False
) -> dict[str, str]:
    """Load compat/original-titles.json, keyed by uppercase SHA-1."""
    path = pathlib.Path(path)
    if allow_missing and not path.exists():
        return {}
    document = read_json(path, "original title data")
    if not isinstance(document, dict):
        raise CompatError("original title data: top-level value must be an object")
    if document.get("schema") != 1:
        raise CompatError("original title data: unsupported schema (expected 1)")
    entries = document.get("entries")
    if not isinstance(entries, dict):
        raise CompatError("original title data: 'entries' must be an object")
    result: dict[str, str] = {}
    for raw_sha, raw_title in entries.items():
        sha1 = normalize_sha1(raw_sha, "original title data key")
        context = f"original title data entry {sha1}"
        if not isinstance(raw_title, str) or not raw_title.strip():
            raise CompatError(f"{context}: title must be a non-empty string")
        if raw_title != raw_title.strip():
            raise CompatError(f"{context}: title must not have leading or trailing whitespace")
        if sha1 in result:
            raise CompatError(f"{context}: duplicate SHA-1")
        result[sha1] = raw_title
    return result
