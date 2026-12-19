(() => {
  'use strict';

  const PAGE_SIZE = 100;
  const collator = new Intl.Collator('en', { numeric: true, sensitivity: 'base' });
  const SORT_KEYS = new Set(['title-asc', 'title-desc', 'year-desc', 'year-asc', 'publisher-asc']);
  const LANGUAGE_NAMES = {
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
  const CGB_LABELS = {
    dmg: 'DMG (original Game Boy)',
    'cgb-compatible': 'CGB compatible (dual mode)',
    'cgb-only': 'CGB only',
  };
  const STATUS_SOURCE_LABELS = {
    record: 'Playability record',
    mapper: 'Derived from the cartridge mapper',
    default: 'Default (no play-test record yet)',
  };

  const state = {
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
      metaLicense: 'meta-license',
      mapperChips: 'mapper-chips',
      statusLegend: 'status-legend',
      footerBuilt: 'footer-built',
      gameDialog: 'game-dialog',
      dialogBadges: 'dialog-badges',
      dialogBody: 'dialog-body',
      dialogClose: 'dialog-close',
      themeToggle: 'theme-toggle',
    };
    for (const [key, id] of Object.entries(ids)) {
      el[key] = document.getElementById(id);
    }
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
    return Number(value || 0).toLocaleString('en-US');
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
    return `${value} bytes`;
  }

  function snapshotLabel(datVersions) {
    if (!datVersions || typeof datVersions !== 'object') return '—';
    const entries = Object.entries(datVersions);
    if (!entries.length) return '—';
    const values = new Set(entries.map(([, value]) => value));
    if (values.size === 1) return entries[0][1];
    return entries.map(([key, value]) => `${key} ${value}`).join(' · ');
  }

  function formatLanguages(entry) {
    const names = (entry.languages || []).map((code) => LANGUAGE_NAMES[code] || code);
    let text = names.length ? names.join(', ') : 'Unknown';
    if (entry.languagesInferred) text += ' (inferred from region)';
    return text;
  }

  function statusLabel(status) {
    return state.statusMeta.get(status)?.label || status;
  }

  function buildSearchText(entry) {
    const cartridge = entry.cartridge;
    return [
      entry.title,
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

  function populateFilters() {
    const meta = state.meta;
    const counts = meta.counts;
    const mapperSupport = counts.mapperSupport || {};
    const entriesByMapper = mapperSupport.entriesByMapper || {};

    fillSelect(el.platformFilter, [
      ['', 'All platforms'],
      ['GB', 'Game Boy'],
      ['GBC', 'Game Boy Color'],
    ]);

    fillSelect(el.statusFilter, [
      ['', 'All statuses'],
      ...meta.statuses.map((status) => [status.id, status.label]),
    ]);

    const mapperOptions = [['', 'All cartridges']];
    for (const mapper of Object.keys(entriesByMapper)) {
      mapperOptions.push([mapper, mapper]);
    }
    const unknownCount = counts.mapperSources?.unknown || 0;
    if (unknownCount > 0) {
      mapperOptions.push(['__unknown__', 'Unknown header']);
    }
    fillSelect(el.mapperFilter, mapperOptions);

    const regionCounts = new Map();
    for (const entry of state.entries) {
      const region = entry.region || 'Unknown';
      regionCounts.set(region, (regionCounts.get(region) || 0) + 1);
    }
    const regions = Array.from(regionCounts.keys()).sort((a, b) => collator.compare(a, b));
    fillSelect(el.regionFilter, [
      ['', 'All regions'],
      ...regions.map((region) => [region, region]),
    ]);
  }

  function populateStaticContent() {
    const meta = state.meta;
    const counts = meta.counts;

    el.heroTotal.textContent = formatNumber(meta.total);
    el.heroGb.textContent = formatNumber(meta.platformCounts?.GB || 0);
    el.heroGbc.textContent = formatNumber(meta.platformCounts?.GBC || 0);
    el.heroSnapshot.textContent = snapshotLabel(meta.datVersions);
    el.librarySource.textContent = `No-Intro ${snapshotLabel(meta.datVersions)} · ${formatNumber(meta.total)} official entries`;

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
      ? `${percent(tested, meta.total)} of the official set`
      : 'No play-tests recorded yet';
    el.statPlayable.textContent = formatNumber(playable);
    el.statPlayableNote.textContent = tested
      ? `${percent(playable, meta.total)} of all official ROMs`
      : 'Waiting for the first playable result';
    el.statIssues.textContent = formatNumber(knownIssues);
    el.statIssuesNote.textContent = `${formatNumber(testsIssues)} play-test ${testsIssues === 1 ? 'issue' : 'issues'} · ${formatNumber(unsupported)} unsupported mapper${unsupported === 1 ? '' : 's'}`;
    el.statUntested.textContent = formatNumber(untested);
    el.statUntestedNote.textContent = `${percent(untested, meta.total)} awaiting a play-test`;

    el.metaDatVersions.textContent = `No-Intro ${snapshotLabel(meta.datVersions)}`;
    if (meta.sourceCommit) {
      const href = `${meta.sourceUrl || 'https://github.com/libretro/libretro-database'}/commit/${encodeURIComponent(meta.sourceCommit)}`;
      el.metaSourceCommit.href = href;
      el.metaSourceCommit.title = meta.sourceCommit;
      el.metaSourceCommit.innerHTML = `<code>${escapeHtml(meta.sourceCommit.slice(0, 10))}</code>`;
    }
    el.metaGenerated.textContent = meta.generated ? meta.generated.slice(0, 10) : '—';
    el.metaLicense.textContent = meta.sourceLicense || 'CC BY-SA 4.0';
    if (meta.sourceLicenseUrl) el.metaLicense.href = meta.sourceLicenseUrl;
    el.footerBuilt.textContent = meta.generated ? `Built ${meta.generated.slice(0, 10)}` : 'Compatibility data';

    el.statusLegend.innerHTML = meta.statuses
      .map((status) => {
        const count = counts.status?.[status.id] || 0;
        return `<div class="legend-item">
          <span class="status-badge status-${escapeHtml(status.id)}"><span class="status-dot"></span>${escapeHtml(status.label)}</span>
          <p>${escapeHtml(status.description)}</p>
          <span class="legend-count">${formatNumber(count)}</span>
        </div>`;
      })
      .join('');

    const supported = new Set(counts.mapperSupport?.supportedMappers || []);
    const mapperChips = [];
    for (const [mapper, count] of Object.entries(counts.mapperSupport?.entriesByMapper || {})) {
      const tone = supported.has(mapper) ? 'supported' : 'unsupported';
      mapperChips.push(
        `<button class="mapper-chip ${tone}" type="button" data-mapper="${escapeHtml(mapper)}" title="Filter the library by ${escapeHtml(mapper)}">${escapeHtml(mapper)} <span>${formatNumber(count)}</span></button>`
      );
    }
    const unknownCount = counts.mapperSources?.unknown || 0;
    if (unknownCount > 0) {
      mapperChips.push(
        `<button class="mapper-chip unknown" type="button" data-mapper="__unknown__" title="Entries without a cartridge header in the snapshot">Unknown header <span>${formatNumber(unknownCount)}</span></button>`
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
          ? ' <span class="inferred-mark" title="Inferred from another release with the same title" aria-label="Inferred">≈</span>'
          : '';
      const features = (cartridge.features || []).filter(
        (feature) => feature.toLowerCase() !== cartridge.mapper.toLowerCase()
      );
      const featureHtml = features.length
        ? `<div class="cart-features">${escapeHtml(features.join(' · '))}</div>`
        : '';
      cartHtml = `<div class="cart-line"><span class="cart-mapper${cartridge.supported ? '' : ' cart-unsupported'}">${escapeHtml(cartridge.mapper)}</span>${inferred}</div>${featureHtml}`;
    }

    const subParts = [entry.publisher || entry.developer, entry.year || '', entry.region].filter(Boolean);
    const note = entry.notes
      ? `<div class="status-note" title="${escapeHtml(entry.notes)}">${escapeHtml(entry.notes)}</div>`
      : '';
    const description = state.statusMeta.get(entry.status)?.description || '';
    const platformClass = entry.platform === 'GBC' ? 'pill-gbc' : 'pill-gb';
    const mobileCart = cartridge
      ? `<span>${escapeHtml(cartridge.mapper)}${cartridge.source === 'inferred' ? ' ≈' : ''}</span>`
      : '';
    return `<tr data-sha1="${escapeHtml(entry.sha1)}">
      <td class="col-game">
        <button class="game-title-button" type="button" title="Open game details">${escapeHtml(entry.title)}</button>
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
    const button = (target, symbol, label, disabled) =>
      `<button class="page-btn" type="button" data-page="${target}" aria-label="${label}"${disabled ? ' disabled' : ''}>${symbol}</button>`;
    return [
      button(1, '«', 'First page', page === 1),
      button(page - 1, '‹', 'Previous page', page === 1),
      `<span class="page-info">Page <strong>${page}</strong> of ${pages}</span>`,
      button(page + 1, '›', 'Next page', page === pages),
      button(pages, '»', 'Last page', page === pages),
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
      el.resultsSummary.textContent = `No games match these filters (${formatNumber(total)} official ROMs in total).`;
      return;
    }

    el.gamesBody.innerHTML = slice.map(rowHtml).join('');
    const first = start + 1;
    const last = Math.min(start + PAGE_SIZE, matches);
    const filteredNote = matches !== total ? ` (of ${formatNumber(total)} official ROMs)` : '';
    el.resultsSummary.innerHTML = `Showing <strong>${formatNumber(first)}–${formatNumber(last)}</strong> of <strong>${formatNumber(matches)}</strong> matching games${filteredNote}`;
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

  function openGame(sha1, options = {}) {
    const entry = state.entryBySha1.get(String(sha1).toUpperCase());
    if (!entry) return;
    fillDialog(entry);
    if (!el.gameDialog.open) {
      if (typeof el.gameDialog.showModal === 'function') {
        el.gameDialog.showModal();
      } else {
        el.gameDialog.setAttribute('open', '');
      }
    }
    document.body.classList.add('modal-open');
    if (options.updateHash !== false) setUrlHash(`game=${entry.sha1}`);
    el.dialogBody.scrollTop = 0;
  }

  function hashRow(label, value) {
    const shown = value || '—';
    return `<div class="hash-row">
      <span>${escapeHtml(label)}</span>
      <code class="hash-value">${escapeHtml(shown)}</code>
      <button class="copy-btn" type="button" data-copy="${escapeHtml(shown)}">Copy</button>
    </div>`;
  }

  function fillDialog(entry) {
    const status = state.statusMeta.get(entry.status) || {
      label: entry.status,
      description: '',
    };
    const cartridge = entry.cartridge;
    const platformClass = entry.platform === 'GBC' ? 'pill-gbc' : 'pill-gb';
    el.dialogBadges.innerHTML = `
      <span class="pill ${platformClass}">${escapeHtml(entry.platform)}</span>
      <span class="status-badge status-${escapeHtml(entry.status)}"><span class="status-dot"></span>${escapeHtml(status.label)}</span>`;
    el.dialogClose.setAttribute('aria-label', `Close details for ${entry.title}`);

    let cartSection;
    if (cartridge) {
      const features = cartridge.features
        .filter((feature) => feature.toLowerCase() !== cartridge.mapper.toLowerCase())
        .map((feature) => `<span class="feature-chip">${escapeHtml(feature)}</span>`)
        .join('');
      const featuresHtml = features
        ? `<div class="feature-chips">${features}</div>`
        : '<span class="detail-muted" style="margin:0">None</span>';
      const sourceText =
        cartridge.source === 'inferred'
          ? 'Inferred from another release of the same title (header not matched directly).'
          : 'Read from the cartridge header matched by SHA-1.';
      cartSection = `<section class="detail-block">
        <h3>Cartridge</h3>
        <p class="cart-headline">
          <strong>${escapeHtml(cartridge.mapper)}</strong>
          <code>0x${cartridge.type.toString(16).toUpperCase().padStart(2, '0')}</code>
          <span class="support-tag ${cartridge.supported ? 'supported' : 'unsupported'}">${cartridge.supported ? 'Implemented' : 'Not implemented'}</span>
        </p>
        <p class="detail-muted">${escapeHtml(sourceText)}</p>
        <dl class="detail-list">
          <dt>Hardware</dt><dd>${featuresHtml}</dd>
          <dt>CGB mode</dt><dd>${escapeHtml(CGB_LABELS[cartridge.cgb] || cartridge.cgb)}</dd>
          <dt>SGB flag</dt><dd>${cartridge.sgb ? 'SGB enhanced' : '—'}</dd>
        </dl>
      </section>`;
    } else {
      cartSection = `<section class="detail-block">
        <h3>Cartridge</h3>
        <p class="detail-muted" style="margin-top:0">The cartridge header for this release was not part of the local snapshot, so mapper details are unknown. The entry is still part of the official No-Intro list.</p>
      </section>`;
    }

    const noteHtml = entry.notes
      ? `<div class="dialog-note"><strong>Notes</strong>${escapeHtml(entry.notes)}</div>`
      : '';
    const sourceLabel = STATUS_SOURCE_LABELS[entry.statusSource] || entry.statusSource || '—';
    const linkHtml = entry.link
      ? `<p style="margin:10px 0 0"><a class="dialog-link" href="${escapeHtml(entry.link)}" target="_blank" rel="noopener noreferrer">Reference link ↗</a></p>`
      : '';
    const yearText = entry.year ? String(entry.year) : '—';
    const sizeText = formatSize(entry.size);

    el.dialogBody.innerHTML = `
      <h2 id="dialog-title">${escapeHtml(entry.title)}</h2>
      <p class="dialog-name">${escapeHtml(entry.name)}</p>
      ${noteHtml}
      <div class="dialog-grid">
        <section class="detail-block">
          <h3>Release</h3>
          <dl class="detail-list">
            <dt>Publisher</dt><dd>${escapeHtml(entry.publisher || '—')}</dd>
            <dt>Developer</dt><dd>${escapeHtml(entry.developer || '—')}</dd>
            <dt>Genre</dt><dd>${escapeHtml(entry.genre || '—')}</dd>
            <dt>Released</dt><dd>${escapeHtml(yearText)}</dd>
            <dt>Region</dt><dd>${escapeHtml(entry.region || '—')}</dd>
            <dt>Languages</dt><dd>${escapeHtml(formatLanguages(entry))}</dd>
            <dt>Serial</dt><dd>${escapeHtml(entry.serial || '—')}</dd>
            <dt>ROM size</dt><dd>${escapeHtml(sizeText)} (${formatNumber(entry.size)} bytes)</dd>
          </dl>
        </section>
        ${cartSection}
        <section class="detail-block detail-wide">
          <h3>Play-test record</h3>
          <div class="status-line">
            <span class="status-badge status-${escapeHtml(entry.status)}"><span class="status-dot"></span>${escapeHtml(status.label)}</span>
            <span class="detail-muted">${escapeHtml(status.description || '')}</span>
          </div>
          <dl class="detail-list">
            <dt>Source</dt><dd>${escapeHtml(sourceLabel)}</dd>
            <dt>Tested with</dt><dd>${escapeHtml(entry.testedWith || '—')}</dd>
            <dt>Tested on</dt><dd>${escapeHtml(entry.testedOn || '—')}</dd>
          </dl>
          ${linkHtml}
        </section>
        <section class="detail-block detail-wide">
          <h3>Identifiers</h3>
          <div class="hash-list">
            ${hashRow('SHA-1', entry.sha1)}
            ${hashRow('CRC32', entry.crc32)}
            ${hashRow('MD5', entry.md5)}
          </div>
        </section>
      </div>`;
  }

  function openFromHash() {
    const hash = window.location.hash || '';
    const match = /^#game=([0-9A-Fa-f]{40})$/.exec(hash);
    if (match) {
      const sha1 = match[1].toUpperCase();
      if (state.entryBySha1.has(sha1)) {
        openGame(sha1, { updateHash: false });
        return;
      }
    }
    if (el.gameDialog && el.gameDialog.open) el.gameDialog.close();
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
    el.themeToggle.setAttribute('aria-label', `Switch to ${next} theme`);
    el.themeToggle.title = `Switch to ${next} theme`;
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
      const row = event.target.closest('tr[data-sha1]');
      if (!row) return;
      openGame(row.dataset.sha1);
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

    el.dialogClose.addEventListener('click', () => el.gameDialog.close());
    el.gameDialog.addEventListener('click', (event) => {
      if (event.target === el.gameDialog) el.gameDialog.close();
    });
    el.gameDialog.addEventListener('close', () => {
      document.body.classList.remove('modal-open');
      if (window.location.hash.startsWith('#game=')) setUrlHash('');
    });
    el.dialogBody.addEventListener('click', async (event) => {
      const button = event.target.closest('button[data-copy]');
      if (!button) return;
      const text = button.getAttribute('data-copy') || '';
      const ok = await copyText(text);
      button.textContent = ok ? 'Copied' : 'Copy failed';
      window.clearTimeout(button._copyTimer);
      button._copyTimer = window.setTimeout(() => {
        button.textContent = 'Copy';
      }, 1400);
    });

    window.addEventListener('hashchange', openFromHash);
  }

  function showError(error) {
    console.error(error);
    el.errorPanel.hidden = false;
    el.emptyPanel.hidden = true;
    el.gamesTable.hidden = true;
    el.paginationTop.hidden = true;
    el.paginationBottom.hidden = true;
    el.resultsSummary.textContent = 'Compatibility data unavailable.';
    const message = error && error.message ? error.message : '';
    el.errorMessage.textContent = message
      ? `The data file could not be loaded (${message}).`
      : 'The data file could not be loaded.';
  }

  async function loadData() {
    try {
      const response = await fetch('./data/qnemu-compat.json', { cache: 'no-cache' });
      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      const data = await response.json();
      if (!data || typeof data !== 'object' || !data.meta || !Array.isArray(data.entries)) {
        throw new Error('unexpected data format');
      }
      if (!Array.isArray(data.meta.statuses)) {
        throw new Error('missing status metadata');
      }
      state.meta = data.meta;
      state.statusMeta = new Map(data.meta.statuses.map((status) => [status.id, status]));
      state.entries = data.entries.map((entry) => ({
        ...entry,
        sha1: String(entry.sha1 || '').toUpperCase(),
        _search: buildSearchText(entry),
      }));
      state.entryBySha1 = new Map(state.entries.map((entry) => [entry.sha1, entry]));
      state.entries.sort(compareTitle);
      populateFilters();
      populateStaticContent();
      readUrlState();
      applyFilters();
      openFromHash();
    } catch (error) {
      showError(error);
    }
  }

  function init() {
    cacheElements();
    bindEvents();
    applyThemeButton();
    loadData();
  }

  init();
})();
