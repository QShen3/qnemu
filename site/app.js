(() => {
  'use strict';

  const I18N = window.QNEMU_I18N;
  const LANGUAGES = I18N.languages;
  const MESSAGES = I18N.translations;
  const DEFAULT_LANGUAGE = I18N.defaultLanguage || 'en';
  const PAGE_SIZE = 100;
  const collator = new Intl.Collator('en', { numeric: true, sensitivity: 'base' });
  const SORT_KEYS = new Set(['title-asc', 'title-desc', 'year-desc', 'year-asc', 'publisher-asc']);

  const LANGUAGE_BCP47 = {
    En: 'en',
    Ja: 'ja',
    Fr: 'fr',
    De: 'de',
    Es: 'es',
    It: 'it',
    Nl: 'nl',
    Pt: 'pt',
    Sv: 'sv',
    No: 'no',
    Da: 'da',
    Fi: 'fi',
    Zh: 'zh',
    Ko: 'ko',
    Pl: 'pl',
    Ru: 'ru',
  };
  const LANGUAGE_NAMES_FALLBACK = {
    En: 'English',
    Ja: 'Japanese',
    Fr: 'French',
    De: 'German',
    Es: 'Spanish',
    It: 'Italian',
    Nl: 'Dutch',
    Pt: 'Portuguese',
    Sv: 'Swedish',
    No: 'Norwegian',
    Da: 'Danish',
    Fi: 'Finnish',
    Zh: 'Chinese',
    Ko: 'Korean',
    Pl: 'Polish',
    Ru: 'Russian',
  };
  const CGB_LABEL_KEYS = {
    dmg: 'cgb.dmg',
    'cgb-compatible': 'cgb.cgb-compatible',
    'cgb-only': 'cgb.cgb-only',
  };
  const STATUS_SOURCE_KEYS = {
    record: 'statusSource.record',
    mapper: 'statusSource.mapper',
    default: 'statusSource.default',
  };
  const MAPPER_LABEL_KEYS = {
    'ROM only': 'mapper.romOnly',
    Camera: 'mapper.camera',
  };
  const FEATURE_KEYS = {
    RAM: 'feature.RAM',
    Battery: 'feature.Battery',
    RTC: 'feature.RTC',
    Tilt: 'feature.Tilt',
    EEPROM: 'feature.EEPROM',
    Flash: 'feature.Flash',
    Camera: 'feature.Camera',
  };
  const COMPACT_DATA_VERSION = 3;
  const HASH_DATA_VERSION = 1;
  const DICTIONARY_FIELDS = new Set([
    'platform',
    'region',
    'languages',
    'developer',
    'publisher',
    'genre',
    'serial',
    'notes',
    'testedWith',
    'testedOn',
    'link',
    'cartridge',
    'status',
    'statusSource',
  ]);
  const HEX_DIGITS = '0123456789ABCDEF';
  const HASH_DATA_FIELDS = ['sha1', 'md5', 'crc32'];

  const state = {
    lang: DEFAULT_LANGUAGE,
    meta: null,
    entries: [],
    entryBySha1: new Map(),
    statusMeta: new Map(),
    filtered: [],
    pages: 1,
    page: 1,
    query: '',
    platform: '',
    status: '',
    mapper: '',
    region: '',
    sort: 'title-asc',
    activeId: null,
    hashesLoaded: false,
    hashPromise: null,
    hashError: null,
    loadError: null,
  };

  const el = {};
  let searchTimer = 0;

  function cacheElements() {
    const ids = {
      filters: 'filters',
      searchInput: 'search-input',
      platformFilter: 'platform-filter',
      statusFilter: 'status-filter',
      mapperFilter: 'mapper-filter',
      regionFilter: 'region-filter',
      sortSelect: 'sort-select',
      resetFilters: 'reset-filters',
      resultsSummary: 'results-summary',
      paginationTop: 'pagination-top',
      paginationBottom: 'pagination-bottom',
      gamesTable: 'games-table',
      gamesBody: 'games-body',
      errorPanel: 'error-panel',
      errorMessage: 'error-message',
      emptyPanel: 'empty-panel',
      emptyReset: 'empty-reset',
      heroTotal: 'hero-total',
      heroGb: 'hero-gb',
      heroGbc: 'hero-gbc',
      heroSnapshot: 'hero-snapshot',
      statTotal: 'stat-total',
      statTotalNote: 'stat-total-note',
      statTested: 'stat-tested',
      statTestedNote: 'stat-tested-note',
      statPlayable: 'stat-playable',
      statPlayableNote: 'stat-playable-note',
      statIssues: 'stat-issues',
      statIssuesNote: 'stat-issues-note',
      statUntested: 'stat-untested',
      statUntestedNote: 'stat-untested-note',
      librarySource: 'library-source',
      metaDatVersions: 'meta-dat-versions',
      metaSourceCommit: 'meta-source-commit',
      metaGenerated: 'meta-generated',
      mapperChips: 'mapper-chips',
      statusLegend: 'status-legend',
      footerBuilt: 'footer-built',
      gameDialog: 'game-dialog',
      dialogBadges: 'dialog-badges',
      dialogBody: 'dialog-body',
      dialogClose: 'dialog-close',
      themeToggle: 'theme-toggle',
      languageSelect: 'language-select',
    };
    for (const [key, id] of Object.entries(ids)) {
      el[key] = document.getElementById(id);
    }
  }

  function getLanguage() {
    return LANGUAGES.find((language) => language.code === state.lang) || LANGUAGES[0];
  }

  function t(key, vars) {
    const current = MESSAGES[state.lang] || {};
    const fallback = MESSAGES[DEFAULT_LANGUAGE] || {};
    let template = Object.prototype.hasOwnProperty.call(current, key) ? current[key] : fallback[key];
    if (template === undefined) template = key;
    if (vars) {
      template = template.replace(/\{(\w+)\}/g, (match, name) =>
        Object.prototype.hasOwnProperty.call(vars, name) ? String(vars[name]) : match
      );
    }
    return template;
  }

  function detectInitialLanguage() {
    const params = new URLSearchParams(window.location.search);
    const fromUrl = I18N.normalizeLanguage(params.get('lang'));
    if (fromUrl) return fromUrl;
    try {
      const saved = I18N.normalizeLanguage(localStorage.getItem('qnemu-lang'));
      if (saved) return saved;
    } catch (error) {
      // Storage may be unavailable; fall through to browser detection.
    }
    const candidates =
      navigator.languages && navigator.languages.length
        ? navigator.languages
        : [navigator.language];
    for (const candidate of candidates) {
      const normalized = I18N.normalizeLanguage(candidate);
      if (normalized) return normalized;
    }
    return DEFAULT_LANGUAGE;
  }

  function escapeHtml(value) {
    return String(value ?? '').replace(/[&<>"']/g, (character) => {
      switch (character) {
        case '&':
          return '&amp;';
        case '<':
          return '&lt;';
        case '>':
          return '&gt;';
        case '"':
          return '&quot;';
        default:
          return '&#39;';
      }
    });
  }

  function formatNumber(value) {
    return Number(value || 0).toLocaleString(getLanguage().locale || 'en-US');
  }

  function percent(part, total) {
    if (!total) return '0%';
    return `${Math.round((part / total) * 100)}%`;
  }

  function formatSize(bytes) {
    const value = Number(bytes);
    if (!Number.isFinite(value) || value <= 0) return '—';
    if (value % (1024 * 1024) === 0) return `${value / (1024 * 1024)} MiB`;
    if (value % 1024 === 0) return `${value / 1024} KiB`;
    return `${value} ${t('dialog.bytes')}`;
  }

  function snapshotLabel(datVersions) {
    if (!datVersions || typeof datVersions !== 'object') return '—';
    const entries = Object.entries(datVersions);
    if (!entries.length) return '—';
    const values = new Set(entries.map(([, value]) => value));
    if (values.size === 1) return entries[0][1];
    return entries.map(([key, value]) => `${key} ${value}`).join(' · ');
  }

  function languageName(code) {
    const bcp47 = LANGUAGE_BCP47[code];
    if (!bcp47) return code;
    try {
      if (typeof Intl.DisplayNames === 'function') {
        const locale = getLanguage().locale || 'en-US';
        const name = new Intl.DisplayNames([locale], { type: 'language' }).of(bcp47);
        if (name && name.toLowerCase() !== bcp47) return name;
      }
    } catch (error) {
      // Fall back to the built-in English names below.
    }
    return LANGUAGE_NAMES_FALLBACK[code] || code;
  }

  function formatLanguages(entry) {
    const names = (entry.languages || []).map(languageName);
    const separator = t('list.separator');
    let text = names.length ? names.join(separator) : t('dialog.unknown');
    if (entry.languagesInferred) text += t('dialog.inferredFromRegion');
    return text;
  }

  function titleIdentity(value) {
    let text = String(value || '');
    if (typeof text.normalize === 'function') text = text.normalize('NFKD');
    return text
      .replace(/[\u0300-\u036f]/g, '')
      .toLowerCase()
      .replace(/&/g, 'and')
      .replace(/[^0-9a-z\u3040-\u30ff\u3400-\u9fff\uac00-\ud7af]+/g, '');
  }

  function entryOriginalTitle(entry) {
    const value = String(entry.originalTitle || '').trim();
    if (!value || titleIdentity(value) === titleIdentity(entry.title)) return '';
    return value;
  }

  function originalTitleLang(entry) {
    const languages = entry.languages || [];
    if (languages.length !== 1) return '';
    const bcp47 = LANGUAGE_BCP47[languages[0]];
    return bcp47 || '';
  }

  function regionLabel(raw) {
    if (!raw) return '—';
    const separator = t('list.separator');
    return raw
      .split(/\s*,\s*/)
      .map((token) => {
        const key = `region.${token}`;
        const label = t(key);
        return label === key ? token : label;
      })
      .join(separator);
  }

  function mapperLabel(mapper) {
    const key = MAPPER_LABEL_KEYS[mapper];
    return key ? t(key) : mapper;
  }

  function featureLabel(feature) {
    const key = FEATURE_KEYS[feature];
    return key ? t(key) : feature;
  }

  function statusLabel(status) {
    const key = `status.${status}.label`;
    const label = t(key);
    if (label !== key) return label;
    return state.statusMeta.get(status)?.label || status;
  }

  function statusDescription(status) {
    const key = `status.${status}.description`;
    const description = t(key);
    if (description !== key) return description;
    return state.statusMeta.get(status)?.description || '';
  }

  function entryNote(entry) {
    if (entry.statusSource === 'mapper' && entry.cartridge) {
      return t('notes.unsupportedMapper', { mapper: mapperLabel(entry.cartridge.mapper) });
    }
    return entry.notes || '';
  }

  function buildSearchText(entry) {
    const cartridge = entry.cartridge;
    return [
      entry.title,
      entry.originalTitle,
      entry.name,
      entry.publisher,
      entry.developer,
      entry.genre,
      entry.serial,
      entry.sha1,
      entry.crc32,
      entry.md5,
      entry.region,
      entry.platform,
      entry.year || '',
      ...(entry.languages || []),
      cartridge ? cartridge.mapper : '',
      cartridge ? (cartridge.features || []).join(' ') : '',
    ]
      .join(' ')
      .toLowerCase();
  }

  function decodeHash(value) {
    if (!value) return '';
    const padding = '='.repeat((4 - (value.length % 4)) % 4);
    let binary;
    try {
      binary = window.atob(value + padding);
    } catch (error) {
      return '';
    }
    let hex = '';
    for (let index = 0; index < binary.length; index += 1) {
      const byte = binary.charCodeAt(index);
      hex += HEX_DIGITS[byte >> 4] + HEX_DIGITS[byte & 15];
    }
    return hex;
  }

  function decodeCompactIndex(data) {
    if (!data || typeof data !== 'object' || data.version !== COMPACT_DATA_VERSION) {
      throw new Error('unexpected data format');
    }
    if (!data.meta || !Array.isArray(data.meta.statuses)) {
      throw new Error('missing status metadata');
    }
    if (!Array.isArray(data.schema) || !Array.isArray(data.entries) || !data.dictionaries) {
      throw new Error('unexpected data format');
    }
    const schema = data.schema;
    const dictionaries = data.dictionaries;
    const entries = data.entries.map((row, id) => {
      if (!Array.isArray(row) || row.length !== schema.length) {
        throw new Error('unexpected data format');
      }
      const entry = { _id: id, sha1: '', md5: '', crc32: '' };
      for (let index = 0; index < schema.length; index += 1) {
        const field = schema[index];
        let value = row[index];
        if (DICTIONARY_FIELDS.has(field)) {
          const table = dictionaries[field];
          if (!Array.isArray(table)) throw new Error('unexpected data format');
          value = field === 'cartridge' && value < 0 ? null : table[value];
        } else if (field === 'languagesInferred') {
          value = Boolean(value);
        }
        entry[field] = value;
      }
      entry._search = buildSearchText(entry);
      return entry;
    });
    return { meta: data.meta, entries };
  }

  function queryNeedsHashes() {
    if (!state.query) return false;
    return state.query
      .toLowerCase()
      .split(/\s+/)
      .filter(Boolean)
      .some((term) => /^[0-9a-f]{4,}$/.test(term));
  }

  function applyHashData(data) {
    if (!data || typeof data !== 'object' || data.version !== HASH_DATA_VERSION) {
      throw new Error('unexpected hash data format');
    }
    const total = state.entries.length;
    const columns = {};
    for (const field of HASH_DATA_FIELDS) {
      if (!Array.isArray(data[field]) || data[field].length !== total) {
        throw new Error('unexpected hash data format');
      }
      columns[field] = data[field];
    }
    for (let index = 0; index < total; index += 1) {
      const entry = state.entries[index];
      for (const field of HASH_DATA_FIELDS) {
        entry[field] = decodeHash(columns[field][index]);
      }
      entry._search = buildSearchText(entry);
    }
    state.entryBySha1 = new Map(state.entries.map((entry) => [entry.sha1, entry]));
    state.hashesLoaded = true;
    state.hashError = null;
  }

  function onHashesLoaded() {
    const hash = window.location.hash || '';
    if (state.activeId !== null && el.gameDialog && el.gameDialog.open) {
      refillActiveDialog();
      const entry = state.entries[state.activeId];
      if (entry && entry.sha1 && !/^#game=/i.test(hash)) {
        setUrlHash(`game=${entry.sha1}`);
      }
      return;
    }
    if (/^#game=/i.test(hash)) openFromHash();
  }

  function ensureHashes() {
    if (state.hashesLoaded) return Promise.resolve(true);
    if (state.hashPromise) return state.hashPromise;
    state.hashPromise = (async () => {
      try {
        const response = await fetch('./data/qnemu-compat-hashes.json');
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const data = await response.json();
        applyHashData(data);
        state.hashPromise = null;
        onHashesLoaded();
        return true;
      } catch (error) {
        console.warn('Could not load hash data:', error);
        state.hashError = error instanceof Error ? error : new Error(String(error || ''));
        state.hashPromise = null;
        if (el.gameDialog && el.gameDialog.open) refillActiveDialog();
        return false;
      }
    })();
    return state.hashPromise;
  }

  function scheduleHashesPreload() {
    const preload = () => {
      if (!state.hashesLoaded) ensureHashes();
    };
    if (typeof window.requestIdleCallback === 'function') {
      window.requestIdleCallback(preload, { timeout: 2500 });
    } else {
      window.setTimeout(preload, 1200);
    }
  }

  function compareTitle(a, b) {
    return (
      collator.compare(a.title, b.title) ||
      collator.compare(a.name, b.name) ||
      a.sha1.localeCompare(b.sha1)
    );
  }

  function sortEntries(entries) {
    switch (state.sort) {
      case 'title-desc':
        return entries.sort((a, b) => -compareTitle(a, b) || a.sha1.localeCompare(b.sha1));
      case 'year-desc':
        return entries.sort((a, b) => (b.year || 0) - (a.year || 0) || compareTitle(a, b));
      case 'year-asc':
        return entries.sort(
          (a, b) => (a.year || 9999) - (b.year || 9999) || compareTitle(a, b)
        );
      case 'publisher-asc':
        return entries.sort(
          (a, b) =>
            collator.compare(a.publisher || '\uffff', b.publisher || '\uffff') ||
            compareTitle(a, b)
        );
      case 'title-asc':
      default:
        return entries.sort(compareTitle);
    }
  }

  function makeOption(value, label) {
    const option = document.createElement('option');
    option.value = value;
    option.textContent = label;
    return option;
  }

  function fillSelect(select, options) {
    select.innerHTML = '';
    for (const [value, label] of options) {
      select.appendChild(makeOption(value, label));
    }
  }

  function hasOption(select, value) {
    return Array.from(select.options).some((option) => option.value === value);
  }

  function prefersReducedMotion() {
    return window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  }

  function scrollToLibrary() {
    document.getElementById('library')?.scrollIntoView({
      behavior: prefersReducedMotion() ? 'auto' : 'smooth',
      block: 'start',
    });
  }

  function applyStaticTranslations() {
    const language = getLanguage();
    document.documentElement.lang = language.htmlLang || language.code;
    document.title = t('meta.title');
    const description = document.querySelector('meta[name="description"]');
    if (description) description.setAttribute('content', t('meta.description'));

    document.querySelectorAll('[data-i18n]').forEach((node) => {
      node.textContent = t(node.dataset.i18n);
    });
    document.querySelectorAll('[data-i18n-html]').forEach((node) => {
      node.innerHTML = t(node.dataset.i18nHtml);
    });
    document.querySelectorAll('[data-i18n-attr]').forEach((node) => {
      node.dataset.i18nAttr.split(';').forEach((pair) => {
        const separator = pair.indexOf(':');
        if (separator <= 0) return;
        const attribute = pair.slice(0, separator).trim();
        const key = pair.slice(separator + 1).trim();
        if (attribute && key) node.setAttribute(attribute, t(key));
      });
    });
    el.languageSelect.value = state.lang;
    applyThemeButton();
  }

  function populateFilters() {
    const meta = state.meta;
    const counts = meta.counts;
    const mapperSupport = counts.mapperSupport || {};
    const entriesByMapper = mapperSupport.entriesByMapper || {};

    fillSelect(el.platformFilter, [
      ['', t('filters.platform.all')],
      ['GB', 'Game Boy'],
      ['GBC', 'Game Boy Color'],
    ]);

    fillSelect(el.statusFilter, [
      ['', t('filters.status.all')],
      ...meta.statuses.map((status) => [status.id, statusLabel(status.id)]),
    ]);

    const mapperOptions = [['', t('filters.mapper.all')]];
    for (const mapper of Object.keys(entriesByMapper)) {
      mapperOptions.push([mapper, mapperLabel(mapper)]);
    }
    const unknownCount = counts.mapperSources?.unknown || 0;
    if (unknownCount > 0) {
      mapperOptions.push(['__unknown__', t('filters.mapper.unknown')]);
    }
    fillSelect(el.mapperFilter, mapperOptions);

    const regionCounts = new Map();
    for (const entry of state.entries) {
      const region = entry.region || 'Unknown';
      regionCounts.set(region, (regionCounts.get(region) || 0) + 1);
    }
    const regionCollator = new Intl.Collator(getLanguage().locale || 'en-US', {
      sensitivity: 'base',
    });
    const regions = Array.from(regionCounts.keys()).sort((a, b) =>
      regionCollator.compare(regionLabel(a), regionLabel(b))
    );
    fillSelect(el.regionFilter, [
      ['', t('filters.region.all')],
      ...regions.map((region) => [region, regionLabel(region)]),
    ]);

    el.platformFilter.value = state.platform;
    el.statusFilter.value = state.status;
    el.mapperFilter.value = state.mapper;
    el.regionFilter.value = state.region;
  }

  function populateStaticContent() {
    const meta = state.meta;
    const counts = meta.counts;

    el.heroTotal.textContent = formatNumber(meta.total);
    el.heroGb.textContent = formatNumber(meta.platformCounts?.GB || 0);
    el.heroGbc.textContent = formatNumber(meta.platformCounts?.GBC || 0);
    el.heroSnapshot.textContent = snapshotLabel(meta.datVersions);
    el.librarySource.textContent = t('library.source.value', {
      snapshot: snapshotLabel(meta.datVersions),
      total: formatNumber(meta.total),
    });

    const tested = counts.tested || 0;
    const playable = counts.status?.playable || 0;
    const testsIssues =
      (counts.status?.['minor-issues'] || 0) +
      (counts.status?.['major-issues'] || 0) +
      (counts.status?.['unplayable'] || 0);
    const unsupported = counts.status?.unsupported || 0;
    const knownIssues = testsIssues + unsupported;
    const untested = counts.status?.untested || meta.total;

    el.statTotal.textContent = formatNumber(meta.total);
    el.statTotalNote.textContent = `${formatNumber(meta.platformCounts?.GB || 0)} GB · ${formatNumber(meta.platformCounts?.GBC || 0)} GBC`;
    el.statTested.textContent = formatNumber(tested);
    el.statTestedNote.textContent = tested
      ? t('stats.tested.percent', { percent: percent(tested, meta.total) })
      : t('stats.tested.none');
    el.statPlayable.textContent = formatNumber(playable);
    el.statPlayableNote.textContent = tested
      ? t('stats.playable.percent', { percent: percent(playable, meta.total) })
      : t('stats.playable.none');
    el.statIssues.textContent = formatNumber(knownIssues);
    el.statIssuesNote.textContent = t('stats.issues.note', {
      tests: formatNumber(testsIssues),
      unsupported: formatNumber(unsupported),
    });
    el.statUntested.textContent = formatNumber(untested);
    el.statUntestedNote.textContent = t('stats.untested.percent', {
      percent: percent(untested, meta.total),
    });

    el.metaDatVersions.textContent = `No-Intro ${snapshotLabel(meta.datVersions)}`;
    if (meta.sourceCommit) {
      const href = `${meta.sourceUrl || 'https://github.com/libretro/libretro-database'}/commit/${encodeURIComponent(meta.sourceCommit)}`;
      el.metaSourceCommit.href = href;
      el.metaSourceCommit.title = meta.sourceCommit;
      el.metaSourceCommit.innerHTML = `<code>${escapeHtml(meta.sourceCommit.slice(0, 10))}</code>`;
    }
    el.metaGenerated.textContent = meta.generated ? meta.generated.slice(0, 10) : '—';
    el.footerBuilt.textContent = meta.generated
      ? t('footer.built', { date: meta.generated.slice(0, 10) })
      : t('footer.compat');

    el.statusLegend.innerHTML = meta.statuses
      .map((status) => {
        const count = counts.status?.[status.id] || 0;
        return `<div class="legend-item">
          <span class="status-badge status-${escapeHtml(status.id)}"><span class="status-dot"></span>${escapeHtml(statusLabel(status.id))}</span>
          <p>${escapeHtml(statusDescription(status.id))}</p>
          <span class="legend-count">${formatNumber(count)}</span>
        </div>`;
      })
      .join('');

    const supported = new Set(counts.mapperSupport?.supportedMappers || []);
    const mapperChips = [];
    for (const [mapper, count] of Object.entries(counts.mapperSupport?.entriesByMapper || {})) {
      const tone = supported.has(mapper) ? 'supported' : 'unsupported';
      const label = mapperLabel(mapper);
      mapperChips.push(
        `<button class="mapper-chip ${tone}" type="button" data-mapper="${escapeHtml(mapper)}" title="${escapeHtml(t('chip.filterBy', { mapper: label }))}">${escapeHtml(label)} <span>${formatNumber(count)}</span></button>`
      );
    }
    const unknownCount = counts.mapperSources?.unknown || 0;
    if (unknownCount > 0) {
      mapperChips.push(
        `<button class="mapper-chip unknown" type="button" data-mapper="__unknown__" title="${escapeHtml(t('chip.unknownHeaderTitle'))}">${escapeHtml(t('mapper.unknownHeader'))} <span>${formatNumber(unknownCount)}</span></button>`
      );
    }
    el.mapperChips.innerHTML = mapperChips.join('');
  }

  function readUrlState() {
    const params = new URLSearchParams(window.location.search);
    const candidatePlatform = params.get('platform') || '';
    const candidateStatus = params.get('status') || '';
    const candidateMapper = params.get('mapper') || '';
    const candidateRegion = params.get('region') || '';
    const candidateSort = params.get('sort') || 'title-asc';
    const candidatePage = Number.parseInt(params.get('page') || '1', 10);
    state.query = params.get('q') || '';
    state.platform = hasOption(el.platformFilter, candidatePlatform) ? candidatePlatform : '';
    state.status = hasOption(el.statusFilter, candidateStatus) ? candidateStatus : '';
    state.mapper = hasOption(el.mapperFilter, candidateMapper) ? candidateMapper : '';
    state.region = hasOption(el.regionFilter, candidateRegion) ? candidateRegion : '';
    state.sort = SORT_KEYS.has(candidateSort) ? candidateSort : 'title-asc';
    state.page = Number.isFinite(candidatePage) && candidatePage > 0 ? candidatePage : 1;
    el.searchInput.value = state.query;
    el.platformFilter.value = state.platform;
    el.statusFilter.value = state.status;
    el.mapperFilter.value = state.mapper;
    el.regionFilter.value = state.region;
    el.sortSelect.value = state.sort;
  }

  function syncUrl() {
    const url = new URL(window.location.href);
    const params = new URLSearchParams();
    if (state.lang && state.lang !== DEFAULT_LANGUAGE) params.set('lang', state.lang);
    if (state.query) params.set('q', state.query);
    if (state.platform) params.set('platform', state.platform);
    if (state.status) params.set('status', state.status);
    if (state.mapper) params.set('mapper', state.mapper);
    if (state.region) params.set('region', state.region);
    if (state.sort && state.sort !== 'title-asc') params.set('sort', state.sort);
    if (state.page > 1) params.set('page', String(state.page));
    const query = params.toString();
    url.search = query ? `?${query}` : '';
    window.history.replaceState(null, '', url);
  }

  function setUrlHash(hash) {
    const url = new URL(window.location.href);
    const base = url.pathname + url.search;
    window.history.replaceState(null, '', hash ? `${base}#${hash}` : base);
  }

  function updateResetVisibility() {
    const active = Boolean(
      state.query ||
        state.platform ||
        state.status ||
        state.mapper ||
        state.region ||
        state.sort !== 'title-asc'
    );
    el.resetFilters.hidden = !active;
  }

  function rowHtml(entry) {
    const cartridge = entry.cartridge;
    let cartHtml = '<span class="cart-empty">—</span>';
    if (cartridge) {
      const inferred =
        cartridge.source === 'inferred'
          ? ` <span class="inferred-mark" title="${escapeHtml(t('entry.inferredTitle'))}" aria-label="${escapeHtml(t('entry.inferredAria'))}">≈</span>`
          : '';
      const features = (cartridge.features || []).filter(
        (feature) => feature.toLowerCase() !== cartridge.mapper.toLowerCase()
      );
      const featureHtml = features.length
        ? `<div class="cart-features">${escapeHtml(features.map(featureLabel).join(' · '))}</div>`
        : '';
      cartHtml = `<div class="cart-line"><span class="cart-mapper${cartridge.supported ? '' : ' cart-unsupported'}">${escapeHtml(mapperLabel(cartridge.mapper))}</span>${inferred}</div>${featureHtml}`;
    }

    const subParts = [
      entry.publisher || entry.developer,
      entry.year || '',
      regionLabel(entry.region),
    ].filter(Boolean);
    const original = entryOriginalTitle(entry);
    const originalLang = original ? originalTitleLang(entry) : '';
    const originalHtml = original
      ? `<div class="game-original"${originalLang ? ` lang="${escapeHtml(originalLang)}"` : ''}>${escapeHtml(original)}</div>`
      : '';
    const noteText = entryNote(entry);
    const note = noteText
      ? `<div class="status-note" title="${escapeHtml(noteText)}">${escapeHtml(noteText)}</div>`
      : '';
    const description = statusDescription(entry.status);
    const platformClass = entry.platform === 'GBC' ? 'pill-gbc' : 'pill-gb';
    const mobileCart = cartridge
      ? `<span>${escapeHtml(mapperLabel(cartridge.mapper))}${cartridge.source === 'inferred' ? ' ≈' : ''}</span>`
      : '';
    return `<tr data-id="${entry._id}">
      <td class="col-game">
        <button class="game-title-button" type="button" title="${escapeHtml(t('table.openDetails'))}">${escapeHtml(entry.title)}</button>
        ${originalHtml}
        <div class="game-sub">${escapeHtml(subParts.join(' · '))}</div>
        <div class="mobile-meta"><span class="pill ${platformClass}">${escapeHtml(entry.platform)}</span>${mobileCart}</div>
      </td>
      <td class="col-platform"><span class="pill ${platformClass}">${escapeHtml(entry.platform)}</span></td>
      <td class="col-cart">${cartHtml}</td>
      <td class="col-status">
        <div class="status-cell">
          <span class="status-badge status-${escapeHtml(entry.status)}" title="${escapeHtml(description)}"><span class="status-dot"></span>${escapeHtml(statusLabel(entry.status))}</span>
          ${note}
        </div>
      </td>
    </tr>`;
  }

  function paginationHtml() {
    const page = state.page;
    const pages = state.pages;
    const button = (target, symbol, labelKey, disabled) =>
      `<button class="page-btn" type="button" data-page="${target}" aria-label="${escapeHtml(t(labelKey))}"${disabled ? ' disabled' : ''}>${symbol}</button>`;
    return [
      button(1, '«', 'pagination.first', page === 1),
      button(page - 1, '‹', 'pagination.prev', page === 1),
      `<span class="page-info">${t('pagination.page', { page, pages })}</span>`,
      button(page + 1, '›', 'pagination.next', page === pages),
      button(pages, '»', 'pagination.last', page === pages),
    ].join('');
  }

  function renderResults() {
    const total = state.entries.length;
    const matches = state.filtered.length;
    const pages = state.pages;
    const start = (state.page - 1) * PAGE_SIZE;
    const slice = state.filtered.slice(start, start + PAGE_SIZE);
    const hasResults = matches > 0;

    el.errorPanel.hidden = true;
    el.emptyPanel.hidden = hasResults;
    el.gamesTable.hidden = !hasResults;
    el.paginationTop.hidden = !hasResults || pages <= 1;
    el.paginationBottom.hidden = !hasResults || pages <= 1;

    if (!hasResults) {
      el.gamesBody.innerHTML = '';
      el.paginationTop.innerHTML = '';
      el.paginationBottom.innerHTML = '';
      el.resultsSummary.textContent = t('results.empty', { total: formatNumber(total) });
      return;
    }

    el.gamesBody.innerHTML = slice.map(rowHtml).join('');
    const first = start + 1;
    const last = Math.min(start + PAGE_SIZE, matches);
    const key = matches !== total ? 'results.showingFiltered' : 'results.showing';
    el.resultsSummary.innerHTML = t(key, {
      first: formatNumber(first),
      last: formatNumber(last),
      count: formatNumber(matches),
      total: formatNumber(total),
    });
    const pagesHtml = pages > 1 ? paginationHtml() : '';
    el.paginationTop.innerHTML = pagesHtml;
    el.paginationBottom.innerHTML = pagesHtml;
  }

  function applyFilters() {
    if (!state.meta) return;
    const terms = state.query.toLowerCase().split(/\s+/).filter(Boolean);
    const filtered = state.entries.filter((entry) => {
      if (state.platform && entry.platform !== state.platform) return false;
      if (state.status && entry.status !== state.status) return false;
      if (state.mapper) {
        if (state.mapper === '__unknown__') {
          if (entry.cartridge) return false;
        } else if (!entry.cartridge || entry.cartridge.mapper !== state.mapper) {
          return false;
        }
      }
      if (state.region && (entry.region || 'Unknown') !== state.region) return false;
      if (terms.length && !terms.every((term) => entry._search.includes(term))) return false;
      return true;
    });
    sortEntries(filtered);
    state.filtered = filtered;
    state.pages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
    if (state.page > state.pages) state.page = state.pages;
    if (state.page < 1) state.page = 1;
    renderResults();
    updateResetVisibility();
    syncUrl();
    if (!state.hashesLoaded && queryNeedsHashes()) {
      ensureHashes().then((loaded) => {
        if (loaded && state.meta && state.query && queryNeedsHashes()) applyFilters();
      });
    }
  }

  function resetFilters() {
    clearTimeout(searchTimer);
    state.query = '';
    state.platform = '';
    state.status = '';
    state.mapper = '';
    state.region = '';
    state.sort = 'title-asc';
    state.page = 1;
    el.searchInput.value = '';
    el.platformFilter.value = '';
    el.statusFilter.value = '';
    el.mapperFilter.value = '';
    el.regionFilter.value = '';
    el.sortSelect.value = 'title-asc';
    applyFilters();
  }

  function refillActiveDialog() {
    if (!el.gameDialog || !el.gameDialog.open || state.activeId === null) return;
    const entry = state.entries[state.activeId];
    if (!entry) return;
    const scrollTop = el.dialogBody.scrollTop;
    fillDialog(entry);
    el.dialogBody.scrollTop = scrollTop;
  }

  function openGame(id, options = {}) {
    const entry = state.entries[Number(id)];
    if (!entry) return;
    state.activeId = entry._id;
    fillDialog(entry);
    if (!el.gameDialog.open) {
      if (typeof el.gameDialog.showModal === 'function') {
        el.gameDialog.showModal();
      } else {
        el.gameDialog.setAttribute('open', '');
      }
    }
    document.body.classList.add('modal-open');
    if (options.updateHash !== false && entry.sha1) setUrlHash(`game=${entry.sha1}`);
    if (!state.hashesLoaded) ensureHashes();
    el.dialogBody.scrollTop = 0;
  }

  function hashRow(label, value) {
    const shown = value || (state.hashError ? '—' : '…');
    const copyAttrs = value
      ? ` data-copy="${escapeHtml(value)}"`
      : ' data-copy="" disabled';
    return `<div class="hash-row">
      <span>${escapeHtml(label)}</span>
      <code class="hash-value">${escapeHtml(shown)}</code>
      <button class="copy-btn" type="button"${copyAttrs}>${escapeHtml(t('dialog.copy'))}</button>
    </div>`;
  }

  function fillDialog(entry) {
    const cartridge = entry.cartridge;
    const platformClass = entry.platform === 'GBC' ? 'pill-gbc' : 'pill-gb';
    const label = statusLabel(entry.status);
    const description = statusDescription(entry.status);
    el.dialogBadges.innerHTML = `
      <span class="pill ${platformClass}">${escapeHtml(entry.platform)}</span>
      <span class="status-badge status-${escapeHtml(entry.status)}"><span class="status-dot"></span>${escapeHtml(label)}</span>`;
    el.dialogClose.setAttribute('aria-label', t('dialog.closeFor', { title: entry.title }));

    let cartSection;
    if (cartridge) {
      const features = cartridge.features
        .filter((feature) => feature.toLowerCase() !== cartridge.mapper.toLowerCase())
        .map((feature) => `<span class="feature-chip">${escapeHtml(featureLabel(feature))}</span>`)
        .join('');
      const featuresHtml = features
        ? `<div class="feature-chips">${features}</div>`
        : `<span class="detail-muted" style="margin:0">${escapeHtml(t('dialog.hardwareNone'))}</span>`;
      const sourceText =
        cartridge.source === 'inferred'
          ? t('dialog.cartSourceInferred')
          : t('dialog.cartSourceRom');
      const cgbKey = CGB_LABEL_KEYS[cartridge.cgb];
      const cgbText = cgbKey ? t(cgbKey) : cartridge.cgb;
      cartSection = `<section class="detail-block">
        <h3>${escapeHtml(t('dialog.cartridge'))}</h3>
        <p class="cart-headline">
          <strong>${escapeHtml(mapperLabel(cartridge.mapper))}</strong>
          <code>0x${cartridge.type.toString(16).toUpperCase().padStart(2, '0')}</code>
          <span class="support-tag ${cartridge.supported ? 'supported' : 'unsupported'}">${escapeHtml(t(cartridge.supported ? 'support.implemented' : 'support.unsupported'))}</span>
        </p>
        <p class="detail-muted">${escapeHtml(sourceText)}</p>
        <dl class="detail-list">
          <dt>${escapeHtml(t('dialog.hardware'))}</dt><dd>${featuresHtml}</dd>
          <dt>${escapeHtml(t('dialog.cgbMode'))}</dt><dd>${escapeHtml(cgbText)}</dd>
          <dt>${escapeHtml(t('dialog.sgbFlag'))}</dt><dd>${cartridge.sgb ? escapeHtml(t('dialog.sgbEnhanced')) : '—'}</dd>
        </dl>
      </section>`;
    } else {
      cartSection = `<section class="detail-block">
        <h3>${escapeHtml(t('dialog.cartridge'))}</h3>
        <p class="detail-muted" style="margin-top:0">${escapeHtml(t('dialog.cartSourceUnknown'))}</p>
      </section>`;
    }

    const noteText = entryNote(entry);
    const noteHtml = noteText
      ? `<div class="dialog-note"><strong>${escapeHtml(t('dialog.notes'))}</strong>${escapeHtml(noteText)}</div>`
      : '';
    const sourceKey = STATUS_SOURCE_KEYS[entry.statusSource];
    const sourceLabel = sourceKey ? t(sourceKey) : entry.statusSource || '—';
    const linkHtml = entry.link
      ? `<p style="margin:10px 0 0"><a class="dialog-link" href="${escapeHtml(entry.link)}" target="_blank" rel="noopener noreferrer">${escapeHtml(t('dialog.referenceLink'))}</a></p>`
      : '';
    const yearText = entry.year ? String(entry.year) : '—';
    const sizeText = formatSize(entry.size);
    const original = entryOriginalTitle(entry);
    const originalLang = original ? originalTitleLang(entry) : '';
    const originalHtml = original
      ? `<p class="dialog-original"${originalLang ? ` lang="${escapeHtml(originalLang)}"` : ''}><span class="dialog-original-label">${escapeHtml(t('dialog.originalTitle'))}</span>${escapeHtml(original)}</p>`
      : '';

    el.dialogBody.innerHTML = `
      <h2 id="dialog-title">${escapeHtml(entry.title)}</h2>
      ${originalHtml}
      <p class="dialog-name">${escapeHtml(entry.name)}</p>
      ${noteHtml}
      <div class="dialog-grid">
        <section class="detail-block">
          <h3>${escapeHtml(t('dialog.release'))}</h3>
          <dl class="detail-list">
            <dt>${escapeHtml(t('dialog.publisher'))}</dt><dd>${escapeHtml(entry.publisher || '—')}</dd>
            <dt>${escapeHtml(t('dialog.developer'))}</dt><dd>${escapeHtml(entry.developer || '—')}</dd>
            <dt>${escapeHtml(t('dialog.genre'))}</dt><dd>${escapeHtml(entry.genre || '—')}</dd>
            <dt>${escapeHtml(t('dialog.released'))}</dt><dd>${escapeHtml(yearText)}</dd>
            <dt>${escapeHtml(t('dialog.region'))}</dt><dd>${escapeHtml(regionLabel(entry.region))}</dd>
            <dt>${escapeHtml(t('dialog.languages'))}</dt><dd>${escapeHtml(formatLanguages(entry))}</dd>
            <dt>${escapeHtml(t('dialog.serial'))}</dt><dd>${escapeHtml(entry.serial || '—')}</dd>
            <dt>${escapeHtml(t('dialog.romSize'))}</dt><dd>${escapeHtml(sizeText)} (${formatNumber(entry.size)} ${escapeHtml(t('dialog.bytes'))})</dd>
          </dl>
        </section>
        ${cartSection}
        <section class="detail-block detail-wide">
          <h3>${escapeHtml(t('dialog.playtest'))}</h3>
          <div class="status-line">
            <span class="status-badge status-${escapeHtml(entry.status)}"><span class="status-dot"></span>${escapeHtml(label)}</span>
            <span class="detail-muted">${escapeHtml(description)}</span>
          </div>
          <dl class="detail-list">
            <dt>${escapeHtml(t('dialog.source'))}</dt><dd>${escapeHtml(sourceLabel)}</dd>
            <dt>${escapeHtml(t('dialog.testedWith'))}</dt><dd>${escapeHtml(entry.testedWith || '—')}</dd>
            <dt>${escapeHtml(t('dialog.testedOn'))}</dt><dd>${escapeHtml(entry.testedOn || '—')}</dd>
          </dl>
          ${linkHtml}
        </section>
        <section class="detail-block detail-wide">
          <h3>${escapeHtml(t('dialog.identifiers'))}</h3>
          <div class="hash-list">
            ${hashRow('SHA-1', entry.sha1)}
            ${hashRow('CRC32', entry.crc32)}
            ${hashRow('MD5', entry.md5)}
          </div>
        </section>
      </div>`;
  }

  function resetDialogState() {
    state.activeId = null;
    document.body.classList.remove('modal-open');
    if (window.location.hash.startsWith('#game=')) setUrlHash('');
  }

  function closeDialog() {
    if (el.gameDialog.open) el.gameDialog.close();
    resetDialogState();
  }

  function openFromHash() {
    const hash = window.location.hash || '';
    const match = /^#game=([0-9A-Fa-f]{40})$/.exec(hash);
    if (match) {
      const sha1 = match[1].toUpperCase();
      if (!state.hashesLoaded) {
        ensureHashes();
        return;
      }
      const entry = state.entryBySha1.get(sha1);
      if (entry) {
        openGame(entry._id, { updateHash: false });
        return;
      }
    }
    if (el.gameDialog && el.gameDialog.open) closeDialog();
  }

  async function copyText(text) {
    try {
      if (navigator.clipboard && window.isSecureContext) {
        await navigator.clipboard.writeText(text);
        return true;
      }
    } catch (error) {
      // Fall through to the legacy path.
    }
    try {
      const textarea = document.createElement('textarea');
      textarea.value = text;
      textarea.setAttribute('readonly', '');
      textarea.style.position = 'fixed';
      textarea.style.opacity = '0';
      document.body.appendChild(textarea);
      textarea.select();
      const ok = document.execCommand('copy');
      textarea.remove();
      return ok;
    } catch (error) {
      return false;
    }
  }

  function applyThemeButton() {
    const current = document.documentElement.dataset.theme === 'dark' ? 'dark' : 'light';
    const next = current === 'dark' ? 'light' : 'dark';
    const text = t(next === 'dark' ? 'theme.switchDark' : 'theme.switchLight');
    el.themeToggle.setAttribute('aria-label', text);
    el.themeToggle.title = text;
  }

  function switchLanguage(code, options = {}) {
    const normalized = I18N.normalizeLanguage(code);
    if (!normalized) return;
    state.lang = normalized;
    if (options.persist !== false) {
      try {
        localStorage.setItem('qnemu-lang', normalized);
      } catch (error) {
        // Storage may be disabled; language still applies for this visit.
      }
    }
    applyStaticTranslations();
    if (state.meta) {
      populateFilters();
      populateStaticContent();
      renderResults();
      updateResetVisibility();
      if (el.gameDialog.open && state.activeId !== null) {
        const entry = state.entries[state.activeId];
        if (entry) refillActiveDialog();
      }
      syncUrl();
    } else if (state.loadError) {
      displayLoadError();
    }
  }

  function bindEvents() {
    el.themeToggle.addEventListener('click', () => {
      const next = document.documentElement.dataset.theme === 'dark' ? 'light' : 'dark';
      document.documentElement.dataset.theme = next;
      try {
        localStorage.setItem('qnemu-theme', next);
      } catch (error) {
        // Storage may be disabled; the theme still applies for this visit.
      }
      applyThemeButton();
    });

    el.languageSelect.addEventListener('change', () => {
      switchLanguage(el.languageSelect.value);
    });

    el.filters.addEventListener('submit', (event) => {
      event.preventDefault();
      clearTimeout(searchTimer);
      state.query = el.searchInput.value.trim();
      state.page = 1;
      applyFilters();
    });

    el.searchInput.addEventListener('input', () => {
      clearTimeout(searchTimer);
      searchTimer = window.setTimeout(() => {
        const value = el.searchInput.value.trim();
        if (value === state.query) return;
        state.query = value;
        state.page = 1;
        applyFilters();
      }, 80);
    });

    const bindFilter = (select, key) => {
      select.addEventListener('change', () => {
        state[key] = select.value;
        state.page = 1;
        applyFilters();
      });
    };
    bindFilter(el.platformFilter, 'platform');
    bindFilter(el.statusFilter, 'status');
    bindFilter(el.mapperFilter, 'mapper');
    bindFilter(el.regionFilter, 'region');
    bindFilter(el.sortSelect, 'sort');

    el.resetFilters.addEventListener('click', resetFilters);
    el.emptyReset.addEventListener('click', resetFilters);

    const onPaginationClick = (event) => {
      const button = event.target.closest('button[data-page]');
      if (!button || button.disabled || !state.meta) return;
      const page = Number.parseInt(button.dataset.page, 10);
      if (!Number.isFinite(page) || page === state.page) return;
      state.page = page;
      applyFilters();
      scrollToLibrary();
    };
    el.paginationTop.addEventListener('click', onPaginationClick);
    el.paginationBottom.addEventListener('click', onPaginationClick);

    el.gamesBody.addEventListener('click', (event) => {
      const row = event.target.closest('tr[data-id]');
      if (!row) return;
      openGame(row.dataset.id);
    });

    el.mapperChips.addEventListener('click', (event) => {
      const chip = event.target.closest('.mapper-chip');
      if (!chip || !state.meta) return;
      const value = chip.dataset.mapper || '';
      state.mapper = state.mapper === value ? '' : value;
      state.page = 1;
      el.mapperFilter.value = state.mapper;
      applyFilters();
      scrollToLibrary();
    });

    el.dialogClose.addEventListener('click', closeDialog);
    el.gameDialog.addEventListener('click', (event) => {
      if (event.target === el.gameDialog) closeDialog();
    });
    el.gameDialog.addEventListener('cancel', (event) => {
      event.preventDefault();
      closeDialog();
    });
    el.gameDialog.addEventListener('close', resetDialogState);
    el.dialogBody.addEventListener('click', async (event) => {
      const button = event.target.closest('button[data-copy]');
      if (!button || button.disabled) return;
      const text = button.getAttribute('data-copy') || '';
      if (!text) return;
      const ok = await copyText(text);
      button.textContent = ok ? t('dialog.copied') : t('dialog.copyFailed');
      window.clearTimeout(button._copyTimer);
      button._copyTimer = window.setTimeout(() => {
        button.textContent = t('dialog.copy');
      }, 1400);
    });

    window.addEventListener('hashchange', openFromHash);
  }

  function displayLoadError() {
    const error = state.loadError || {};
    el.errorPanel.hidden = false;
    el.emptyPanel.hidden = true;
    el.librarySource.textContent = t('results.unavailable');
    el.gamesTable.hidden = true;
    el.paginationTop.hidden = true;
    el.paginationBottom.hidden = true;
    el.resultsSummary.textContent = t('results.unavailable');
    const message = error.message || '';
    el.errorMessage.textContent = message
      ? t('error.loaded', { message })
      : t('error.unknown');
  }

  function showError(error) {
    console.error(error);
    state.loadError = error instanceof Error ? error : new Error(String(error || ''));
    displayLoadError();
  }

  async function loadData() {
    try {
      const response = await fetch('./data/qnemu-compat-index.json');
      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      const data = decodeCompactIndex(await response.json());
      state.meta = data.meta;
      state.loadError = null;
      state.statusMeta = new Map(data.meta.statuses.map((status) => [status.id, status]));
      state.entries = data.entries;
      state.entryBySha1 = new Map();
      state.hashesLoaded = false;
      state.hashError = null;
      populateFilters();
      populateStaticContent();
      readUrlState();
      applyFilters();
      openFromHash();
      scheduleHashesPreload();
    } catch (error) {
      showError(error);
    }
  }

  function init() {
    cacheElements();
    state.lang = detectInitialLanguage();
    bindEvents();
    applyStaticTranslations();
    loadData();
  }

  init();
})();
