# Compatibility tracker (GitHub Pages)

The compatibility tracker records how well QNEmu runs every official Game Boy
and Game Boy Color release. It is a static site generated from the built-in
No-Intro snapshot plus play-test records and cartridge-header metadata.

- Live site: <https://blog.qshen.cc/qnemu/> (`qshen3.github.io/qnemu/`
  redirects there through the user site's custom domain)
- Recording results: [`compat/README.md`](../compat/README.md)

## What the page shows

- All **3,149 official entries** from the pinned No-Intro snapshot
  (`qnemu/data/romdb.json`, DAT 2026.10.07: 1,664 GB and 1,485 GBC).
  Non-official statuses (prototype, aftermarket, unlicensed, pirate, homebrew,
  demo) are excluded.
- Per-game publisher, developer, genre, year, region, languages, serial, ROM
  size, CRC32, MD5 and SHA-1 from the database.
- Cartridge mapper, hardware features (RAM, Battery, RTC, Tilt, EEPROM, Flash,
  Camera), CGB mode and SGB flag, read from real cartridge headers.
- A playability status, optional notes, the QNEmu version/commit tested and the
  test date.
- The original release-region title when it differs from the No-Intro title
  (for example `悪魔城ドラキュラ 漆黒たる前奏曲 ダークナイトプレリュード` or
  `Glücksrad`), shown below the title in the list and in the detail dialog.
  Search matches both titles.
- Search, platform / status / cartridge / region filters, sorting, pagination,
  shareable URLs (`?q=`, `?platform=`, `?status=`, `?mapper=`, `?region=`,
  `?sort=`, `?page=`, `?lang=`) and per-game deep links (`#game=<sha1>`).
- Four interface languages: English, Simplified Chinese (`zh-CN`), Traditional
  Chinese (`zh-TW`) and Japanese (`ja`).

## Files

| Path | Purpose |
| ---- | ------- |
| `site/` | Static templates: `index.html`, `app.js`, `i18n.js`, `style.css`, `favicon.svg` |
| `compat/playability.json` | Hand-authored play-test records keyed by SHA-1 |
| `compat/cartridge-types.json` | Generated cartridge-header snapshot (metadata only) |
| `compat/original-titles.json` | Generated release-region title snapshot from GameDataBase (CC BY 4.0) |
| `compat/README.md` | Workflow for recording playability results |
| `tools/compat_common.py` | Shared validation, loaders and atomic JSON writers |
| `tools/compat.py` | CLI to find entries and add/update/remove records |
| `tools/scan_cartridge_headers.py` | Reads ROM headers from a local set and writes `cartridge-types.json` |
| `tools/build_original_titles.py` | Matches GameDataBase CSVs by SHA-1/region and writes `original-titles.json` |
| `tools/build_compat_site.py` | Merges everything, copies `site/` and writes `_site/` |
| `.github/workflows/pages.yml` | Builds and deploys `_site/` to GitHub Pages on `main` |
| `_site/` | Generated output (ignored by git) |

## Build pipeline

`python3 tools/build_compat_site.py --output _site`:

1. Loads `qnemu/data/romdb.json` and keeps entries whose `status` is
   `official`.
2. Loads and validates `compat/playability.json`. Every record must reference
   an official SHA-1; unknown fields, invalid statuses/dates/links and
   non-official entries fail the build. `unsupported` cannot be authored
   manually.
3. Loads `compat/cartridge-types.json` and attaches headers matching by SHA-1.
   For an official entry without a header, if **all** matched releases with the
   same platform and No-Intro title share one cartridge signature (type, mapper,
   support, features, CGB, SGB), that value is cloned and marked `inferred`.
   Conflicting groups and titles with no matched release stay `null` (unknown).
4. Loads `compat/original-titles.json` and attaches the release-region title
   for each official SHA-1. Entries outside the official set fail the build;
   missing titles stay as an empty `originalTitle`.
5. Resolves each entry's status with this priority:
   1. a manual record in `playability.json` (including `untested` with notes);
   2. an unsupported cartridge mapper (`supported: false`) becomes
      `unsupported` with a derived note;
   3. otherwise `untested`.
6. Copies `site/` to `_site/`, writes the data files plus `.nojekyll`, and
   prints coverage counts:
   - `_site/data/qnemu-compat.json`: full readable dataset (linked as raw data
     and kept for external consumers);
   - `_site/data/qnemu-compat-index.json`: compact column/dictionary-encoded
     index fetched by the page on open (no hash columns, so a small payload);
   - `_site/data/qnemu-compat-hashes.json`: base64-packed SHA-1, MD5 and CRC32
     columns fetched after first render/on demand for dialogs, `#game=` deep
     links and hash searches.

The current snapshot has 2,453 exact header matches, 553 inferred headers and
143 entries whose mapper is unknown. All known cartridge types among official
releases are supported now; Game Boy Camera (`0xFC`, 3 entries) appears as
`untested` rather than `unsupported`. `compat/original-titles.json` records
release-region titles for 3,026 entries, 1,611 of which differ from the
No-Intro title after ignoring punctuation and accents; the 123 unmatched
entries are mostly modern World reissues plus a few special releases not
present in GameDataBase.

### Statuses

| Status | Source | Meaning |
| ------ | ------ | ------- |
| `playable` | Manual | Boots and plays through normally |
| `minor-issues` | Manual | Playable with minor glitches or missing optional features |
| `major-issues` | Manual | Boots, but significant parts are broken or missing |
| `unplayable` | Manual | Does not boot or cannot be used |
| `untested` | Manual or default | No play-test recorded yet |
| `unsupported` | Derived from mapper | Cartridge hardware is not implemented |

## Interface languages

`site/i18n.js` holds the English, Simplified Chinese, Traditional Chinese and
Japanese dictionaries plus language-code normalization. The language picker in
the header switches the whole interface without reloading the page; static
markup is tagged with `data-i18n` (text), `data-i18n-html` (text with inline
markup) and `data-i18n-attr` (translated attributes), while `site/app.js`
translates dynamic content (statuses, regions, cartridge features, dialogs,
pagination and summaries).

Language selection order:

1. `?lang=` query parameter (`en`, `zh-CN`, `zh-TW`, `ja`; also accepts forms
   such as `zh-Hans`, `zh-Hant`, `zh-TW`, `ja-JP` and normalizes them);
2. `localStorage["qnemu-lang"]` saved by the language picker;
3. the browser's preferred languages (`navigator.languages`);
4. English fallback.

Non-English choices are written to the URL as `?lang=...` together with the
filter state, so shared links keep their language. `<html lang>` and the page
title/meta description are updated on every switch. Game titles, original
release titles, No-Intro names and manual notes in `playability.json` are shown
as authored; original titles carry a `lang` attribute when the release has one
language.

To add a language, add an entry to `languages` and a complete dictionary to
`translations` in `site/i18n.js` (matching every key in the English block), then
run `python3 tools/build_compat_site.py --output _site`.

On narrow screens the header keeps the brand, GitHub link, compact language
selector and theme toggle; the Library navigation link is hidden below 640px
so everything fits down to 320px widths. CJK font stacks are selected through
the `<html lang>` attribute for Japanese and Traditional Chinese.

## Cartridge header snapshot

`python3 tools/scan_cartridge_headers.py <ROM directories...>` walks a local
ROM collection read-only. It accepts single-ROM `.zip` archives and loose
`.gb` / `.gbc` / `.sgb` files, hashes each ROM, keeps only SHA-1 matches
against official No-Intro entries, and stores header facts:

- mapper classification mirroring `GbMbcFactory` (including the MBC1M and
  M161 heuristics, MBC30 detection, MMM01, HuC1/HuC3, MBC6, MBC7, Camera and
  TAMA5);
- feature tags derived from the type byte (for example MBC3+RTC, MBC7 Tilt +
  EEPROM, MBC6 Flash);
- CGB mode from `0x143` (`0x80` dual-mode, `0xC0` CGB-only, otherwise DMG) and
  SGB flag from `0x146 == 0x03`.

ROM contents, file paths and header titles from the ROMs are never written to
the snapshot. A curated local set that filtered duplicate regions covers the
majority of entries directly; inference fills some gaps and leaves the rest
unknown rather than guessing.

## Original release titles

`python3 tools/build_original_titles.py` downloads the pinned GameDataBase
CSVs (`console_nintendo_gameboy.csv` and `console_nintendo_gameboycolor.csv`,
repo commit `771e409849f4b47f06561b3891d9b4a7b8466fc7`) or reads them from
`--csv-dir`, and writes `compat/original-titles.json`. Candidate rows are
matched by platform and SHA-1; among rows sharing the SHA-1 the best regional
match wins, with language overlap and title similarity to the No-Intro title as
tie-breakers. `Title (exact)` is used as printed on the release, with `=` and
empty values falling back to GameDataBase's `Title`.

The page computes a loose title identity (NFKD, lower-cased, accents and
punctuation removed, `&` normalized to `and`) and only shows the original title
when it differs from the No-Intro title; `originalTitle` is still present in
the data for every matched release. GameDataBase is licensed
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); the attribution is
shown in the page's About section and in `compat/README.md`.

## Local preview

```bash
python3 tools/build_compat_site.py --output _site
python3 -m http.server --directory _site 8000
# open http://127.0.0.1:8000/
```

The page preloads `./data/qnemu-compat-index.json` and then loads
`./data/qnemu-compat-hashes.json` in the background, so it needs HTTP(S);
opening `_site/index.html` directly from disk shows an error panel with the
same hint. Both fetches use the default browser cache (honoring GitHub Pages'
`Cache-Control`/ETag) instead of forcing revalidation on every visit.

## GitHub Pages deployment

- Repository settings: **Pages → Build and deployment → Source: GitHub
  Actions**.
- `.github/workflows/pages.yml` runs on pushes to `main` touching `site/`,
  `compat/`, `qnemu/data/romdb.json`, the build scripts or the workflow itself,
  and on `workflow_dispatch`. It validates the Python tools, runs the site
  build, uploads `_site/` with `actions/upload-pages-artifact` and deploys with
  `actions/deploy-pages`.
- Concurrency group `pages` with `cancel-in-progress: false` avoids cancelling
  a deployment in flight.
- Site URL: <https://blog.qshen.cc/qnemu/>. Because the user site
  (`QShen3/qshen3.github.io`) has the custom domain `blog.qshen.cc`,
  `https://qshen3.github.io/qnemu/` redirects to the same path on that
  domain.

## Updating the No-Intro snapshot

1. Refresh `qnemu/data/romdb.json` with `tools/build_rom_database.py` (see
   [`rom-database.md`](rom-database.md)).
2. Run `python3 tools/build_compat_site.py --output _site` locally. Entries
   removed or renamed in the snapshot make existing SHA-1 records fail with an
   explicit message; fix those records before committing.
3. If new official entries appear, optionally extend the local ROM set and
   rerun `tools/scan_cartridge_headers.py`, and rerun
   `tools/build_original_titles.py` (updating its pinned GameDataBase commit
   when needed) to refresh original titles.
4. Commit and push; the Pages workflow rebuilds and redeploys.

## Generated data schema

`_site/data/qnemu-compat.json` (full raw dataset):

- `meta`: build timestamp, No-Intro source/version/license fields, status
  metadata, counts, mapper support summary.
- `entries[]`: one object per official ROM with `sha1`, `name`, `title`,
  `originalTitle`, `platform`, `region`, `languages`, `languagesInferred`,
  `developer`, `publisher`, `genre`, `year`, `serial`, `size`, `crc32`, `md5`,
  `cartridge` (`type`, `mapper`, `supported`, `features`, `cgb`, `sgb`,
  `source`: `rom` / `inferred`, or `null`), `status`, `statusSource`
  (`record` / `mapper` / `default`), `notes`, `testedWith`, `testedOn` and
  `link`. `originalTitle` is empty when no release-region title is recorded.

`_site/data/qnemu-compat-index.json` (compact format used by `site/app.js`):

- `version`: `3`.
- `meta`: same object as the full dataset.
- `schema`: column order for each row in `entries[]` (`name`, `title`,
  `originalTitle`, `platform`, `region`, `languages`, `languagesInferred`,
  `developer`, `publisher`, `genre`, `year`, `serial`, `size`, `cartridge`,
  `status`, `statusSource`, `notes`, `testedWith`, `testedOn`, `link`).
- `dictionaries`: string/array/object tables (`platform`, `region`,
  `languages`, `developer`, `publisher`, `genre`, `serial`, `notes`,
  `testedWith`, `testedOn`, `link`, `cartridge`, `status`, `statusSource`);
  rows hold dictionary indexes instead of repeating values. A cartridge index
  of `-1` means unknown (`null`), and `languagesInferred` is stored as `0`/`1`.
- `entries[]`: one compact array per official ROM in the same order as the
  full dataset.

`_site/data/qnemu-compat-hashes.json` (on-demand hash columns):

- `version`: `1`.
- `sha1`, `md5`, `crc32`: arrays aligned with the compact `entries[]`; each
  value is standard base64 of the raw hash bytes without `=` padding, which
  `site/app.js` decodes back to uppercase hex.

Hashes are omitted from the index because they are random-looking data that
barely compresses; the index is substantially smaller and renders before the
hash file arrives. The data is derived from libretro-database / No-Intro
(CC BY-SA 4.0) and GameDataBase (CC BY 4.0) and shows the required credit in
the page's About section.
