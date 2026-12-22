# QNEmu compatibility data

This folder feeds the QNEmu compatibility tracker on GitHub Pages
(<https://blog.qshen.cc/qnemu/>).

| File | Role |
| ---- | ---- |
| `playability.json` | Hand-authored play-test records, keyed by No-Intro SHA-1 |
| `cartridge-types.json` | Generated cartridge-header snapshot (mapper, hardware features, CGB/SGB flags); metadata only, never ROM contents |
| `original-titles.json` | Generated release-region title snapshot keyed by No-Intro SHA-1 (GameDataBase, CC BY 4.0) |
| `README.md` | This guide |

The public page lists every **official** Game Boy / Game Boy Color entry from
QNEmu's built-in No-Intro snapshot (3,149 entries in the 2026.10.07 snapshot).
Prototypes, aftermarket, unlicensed, pirate, homebrew and demo dumps are not
included. The interface is available in English, Simplified Chinese,
Traditional Chinese and Japanese; see
[`doc/compatibility-site.md`](../doc/compatibility-site.md) for details.

## Statuses

| Status | Meaning |
| ------ | ------- |
| `playable` | Boots and plays through normally. |
| `minor-issues` | Playable, with minor glitches or missing optional features. |
| `major-issues` | Boots, but significant parts are broken or missing. |
| `unplayable` | Does not boot or cannot be used. |
| `untested` | No play-test recorded yet (also the default for unrecorded games). |
| `unsupported` | Derived automatically when the cartridge mapper is not implemented; never write this by hand. |

## Recording a result

Requires Python 3 (stdlib only). Run from the repository root:

```bash
# 1. Find the official entry and its SHA-1
python3 tools/compat.py find "tetris"

# 2. Record what happened (exact No-Intro name, unique query, or SHA-1)
python3 tools/compat.py set "Tetris (World) (Rev 1)" \
  --status playable \
  --notes "Boots and plays through; saves persist." \
  --tested-with "a1b2c3d"

# Other commands
python3 tools/compat.py list
python3 tools/compat.py stats
python3 tools/compat.py remove "Tetris (World) (Rev 1)"
```

- `set` accepts a SHA-1, the exact No-Intro name, or a unique search query.
  If two entries share a name (the GB and GBC versions of the same title),
  add `--platform GB` or `--platform GBC`.
- `--tested-on` defaults to today for a tested status. Pass an explicit
  `YYYY-MM-DD` or `""` to clear it.
- `--notes`, `--tested-with`, `--tested-on` and `--link` can be updated later
  by running `set` again with only the fields that change. Pass `""` to clear
  a field.
- Only official entries are accepted, and the file is validated before it is
  written.

### File format

`playability.json` is a small JSON document:

```json
{
  "schema": 1,
  "entries": [
    {
      "sha1": "819EFDE3EBD0F52B080A8307979803914D029035",
      "status": "untested",
      "notes": "Mobile Adapter GB is not emulated, so the download path is unavailable."
    }
  ]
}
```

Allowed fields: `sha1`, `status`, `notes`, `testedWith`, `testedOn` (YYYY-MM-DD)
and `link` (http/https). Unknown fields, invalid statuses and non-official
entries fail the site build. `unsupported` is derived from the cartridge
mapper, so it is not a valid hand-authored status.

Entries without a record stay **Untested**. An `untested` record with notes is
useful for documenting a known limitation without claiming a test result.

## Cartridge metadata

`cartridge-types.json` is generated from real cartridge headers in a local
No-Intro ROM collection (read-only). Only header metadata is stored: mapper,
type byte, hardware feature tags (RAM, Battery, RTC, Tilt, EEPROM, Flash,
Camera), CGB mode and SGB flag. No ROM contents, titles from the header or
file paths are written.

```bash
python3 tools/scan_cartridge_headers.py /path/to/GB /path/to/GBC
```

The built-in snapshot was generated from a curated, region-filtered local
set, so it covers 2,453 of the 3,149 official entries directly. At build time
`tools/build_compat_site.py` fills the gap for missing regions or revisions
when every matched release with the same platform and title agrees on the
same cartridge data; those entries are marked **inferred**. Conflicting
groups and titles with no matched release remain unknown (143 entries in the
current snapshot) and the site says so instead of guessing.

All cartridge types currently found among official releases are implemented as
mappers; Game Boy Camera (`0xFC`, 3 entries) is supported and appears as
**Untested** until play-test records are added.

Regenerate the snapshot after adding more ROMs to the local set; the script
only records official entries matched by SHA-1.

## Original release titles

`original-titles.json` maps official SHA-1s to the title printed on the release
in its release region (for example
`悪魔城ドラキュラ 漆黒たる前奏曲 ダークナイトプレリュード` for Japan, or
`Glücksrad` for Germany), sourced from
[GameDataBase](https://github.com/PigSaint/GameDataBase) (CC BY 4.0). It is a
generated snapshot, pinned to a GameDataBase commit:

```bash
python3 tools/build_original_titles.py
python3 tools/build_original_titles.py --csv-dir /path/to/GameDataBase
```

Entries are matched by platform, SHA-1 and region; ties prefer the title
closest to the No-Intro title. The 2026-12-22 snapshot records titles for 3,026
of the 3,149 official entries (1,611 differ from the No-Intro title after
ignoring punctuation and accents). The 123 unmatched entries are mostly modern
World reissues (Limited Run Games, Evercade, ModRetro, Early Days Collection)
plus a few special releases (two Pokémon debug builds, a Retro-Bit reissue and
two Japan-only entries) not present in GameDataBase.
`tools/build_compat_site.py` attaches the value as `originalTitle` and fails if
the snapshot references a non-official SHA-1. The page shows the original title
under the No-Intro title and in the detail dialog only when it differs; search
matches both titles. Edit the generated JSON only for manual corrections, or
prefer updating the builder and regenerating.

## Building and previewing the site

```bash
python3 tools/build_compat_site.py --output _site
python3 -m http.server --directory _site 8000
# open http://127.0.0.1:8000/
```

The build reads `qnemu/data/romdb.json`, `compat/playability.json` and
`compat/cartridge-types.json`, copies `site/`, and writes
`_site/data/qnemu-compat.json` (full dataset) plus the compact
`qnemu-compat-index.json` and on-demand `qnemu-compat-hashes.json` used by the
page. The output directory is ignored by git.

GitHub Actions deploys `main` to Pages through
`.github/workflows/pages.yml` whenever the site, compatibility data, ROM
database or site build scripts change (or on manual dispatch). See
[`doc/compatibility-site.md`](../doc/compatibility-site.md) for the site
architecture and deployment notes.

## License

`qnemu/data/romdb.json` and the metadata derived from it (including the
generated `_site/data/qnemu-compat*.json` files) come from libretro-database /
No-Intro and are licensed under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). Original
release titles in `compat/original-titles.json` come from
[GameDataBase](https://github.com/PigSaint/GameDataBase) and are licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The scripts and
`playability.json` follow QNEmu's MIT license. See
`doc/rom-database.md` for the original database attribution.
