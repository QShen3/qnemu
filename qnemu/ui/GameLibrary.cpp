/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include <QtConcurrent/QtConcurrent>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QDebug>
#include <QtCore/QFileInfo>
#include <QtCore/QMap>
#include <QtCore/QSet>
#include <QtCore/QVariant>
#include <QtCore/QVariantMap>

#include "qnemu/ui/GameLibrary.h"
#include "qnemu/ui/RomArchive.h"
#include "qnemu/gb/cartridge/GbRomInspector.h"
#include "qnemu/fc/cartridge/NesRomInspector.h"

namespace qnemu
{

namespace
{

QString languageName(const QString& code)
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("En"), QStringLiteral("English")},
        {QStringLiteral("Ja"), QStringLiteral("Japanese")},
        {QStringLiteral("Fr"), QStringLiteral("French")},
        {QStringLiteral("De"), QStringLiteral("German")},
        {QStringLiteral("Es"), QStringLiteral("Spanish")},
        {QStringLiteral("It"), QStringLiteral("Italian")},
        {QStringLiteral("Nl"), QStringLiteral("Dutch")},
        {QStringLiteral("Pt"), QStringLiteral("Portuguese")},
        {QStringLiteral("Sv"), QStringLiteral("Swedish")},
        {QStringLiteral("No"), QStringLiteral("Norwegian")},
        {QStringLiteral("Da"), QStringLiteral("Danish")},
        {QStringLiteral("Fi"), QStringLiteral("Finnish")},
        {QStringLiteral("Zh"), QStringLiteral("Chinese")},
        {QStringLiteral("Ko"), QStringLiteral("Korean")},
        {QStringLiteral("Pl"), QStringLiteral("Polish")},
        {QStringLiteral("Ru"), QStringLiteral("Russian")},
    };
    return names.value(code, code);
}

QString languageList(const QStringList& codes)
{
    QStringList names;
    names.reserve(codes.size());
    for (const QString& code : codes) {
        names.append(languageName(code));
    }
    return names.join(QStringLiteral(", "));
}

QString inferredLanguages(const QString& region)
{
    if (region == QStringLiteral("Japan")) {
        return QStringLiteral("Japanese");
    }
    if (region == QStringLiteral("World")) {
        return QStringLiteral("English");
    }
    return {};
}

void applyMetadata(GameEntry& entry, const RomMetadata& metadata)
{
    entry.title = QString::fromStdString(metadata.title);
    entry.publisher = QString::fromStdString(metadata.publisher);
    entry.region = QString::fromStdString(metadata.region);
    entry.platform = QString::fromLatin1(platformDisplayName(metadata.platform));
    entry.platformId = QString::fromLatin1(platformKey(metadata.platform));
}

void applyHash(GameEntry& entry, const RomHash& hash)
{
    entry.crc32 = QString::number(hash.crc32, 16)
        .rightJustified(8, QLatin1Char('0'))
        .toUpper();
    entry.sha1 = QString::fromLatin1(hash.sha1.toHex().toUpper());
}

void finishEntry(GameEntry& entry, const QFileInfo& info)
{
    if (entry.languages.isEmpty()) {
        entry.languages = inferredLanguages(entry.region);
        entry.languagesInferred = !entry.languages.isEmpty();
    }
    if (!entry.verified) {
        entry.status = QStringLiteral("unknown");
    }
    if (entry.title.isEmpty()) {
        entry.title = info.completeBaseName();
    }
}

bool isSupportedRomPath(const QString& path, const RomInspector& inspector)
{
    if (RomArchive::isArchivePath(path)) {
        return true;
    }
    const std::string suffix = QFileInfo(path).suffix().toLower().toStdString();
    return inspector.supportsExtension(suffix);
}

QStringList inspectorExtensions(const RomInspector& inspector)
{
    QStringList extensions;
    for (const std::string& extension : inspector.extensions()) {
        extensions.append(QString::fromStdString(extension));
    }
    return extensions;
}

/// Maps the platform labels stored in a database snapshot ("GB", "GBC", "FC")
/// onto library platform ids.
QSet<QString> platformIdsOf(const RomDatabase& database)
{
    QSet<QString> ids;
    for (const QString& label : database.platforms()) {
        for (const PlatformId platform : allPlatformIds()) {
            if (label.compare(QString::fromLatin1(platformDisplayName(platform)),
                    Qt::CaseInsensitive) == 0) {
                ids.insert(QString::fromLatin1(platformKey(platform)));
            }
        }
    }
    return ids;
}

std::vector<std::unique_ptr<RomInspector>> defaultInspectors()
{
    std::vector<std::unique_ptr<RomInspector>> inspectors;
    inspectors.push_back(createGbRomInspector());
    inspectors.push_back(createNesRomInspector());
    return inspectors;
}

std::vector<std::unique_ptr<RomInspector>> singleInspector(
    std::unique_ptr<RomInspector> inspector)
{
    std::vector<std::unique_ptr<RomInspector>> inspectors;
    inspectors.push_back(std::move(inspector));
    return inspectors;
}

}  // namespace

GameListModel::GameListModel(QObject* parent) : QAbstractListModel(parent)
{
}

int GameListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : games.size();
}

QVariant GameListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= games.size()) {
        return {};
    }

    const GameEntry& game = games.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole:
        return game.title;
    case PublisherRole:
        return game.publisher;
    case DeveloperRole:
        return game.developer;
    case RegionRole:
        return game.region;
    case LanguagesRole:
        return game.languages;
    case LanguagesInferredRole:
        return game.languagesInferred;
    case SerialRole:
        return game.serial;
    case PathRole:
        return game.path;
    case PlatformRole:
        return game.platform;
    case PlatformIdRole:
        return game.platformId;
    case StatusRole:
        return game.status;
    case OfficialRole:
        return game.official;
    case VerifiedRole:
        return game.verified;
    case CrcRole:
        return game.crc32;
    case Sha1Role:
        return game.sha1;
    case DatabaseNameRole:
        return game.databaseName;
    case ArchiveEntryRole:
        return game.archiveEntry;
    case GenreRole:
        return game.genre;
    case YearRole:
        return game.year;
    case MissingRole:
        return game.missing;
    default:
        return {};
    }
}

QHash<int, QByteArray> GameListModel::roleNames() const
{
    return {
        {TitleRole, QByteArrayLiteral("title")},
        {PublisherRole, QByteArrayLiteral("publisher")},
        {DeveloperRole, QByteArrayLiteral("developer")},
        {RegionRole, QByteArrayLiteral("region")},
        {LanguagesRole, QByteArrayLiteral("languages")},
        {LanguagesInferredRole, QByteArrayLiteral("languagesInferred")},
        {SerialRole, QByteArrayLiteral("serial")},
        {PathRole, QByteArrayLiteral("path")},
        {PlatformRole, QByteArrayLiteral("platform")},
        {PlatformIdRole, QByteArrayLiteral("platformId")},
        {StatusRole, QByteArrayLiteral("status")},
        {OfficialRole, QByteArrayLiteral("official")},
        {VerifiedRole, QByteArrayLiteral("verified")},
        {CrcRole, QByteArrayLiteral("crc32")},
        {Sha1Role, QByteArrayLiteral("sha1")},
        {DatabaseNameRole, QByteArrayLiteral("databaseName")},
        {ArchiveEntryRole, QByteArrayLiteral("archiveEntry")},
        {GenreRole, QByteArrayLiteral("genre")},
        {YearRole, QByteArrayLiteral("year")},
        {MissingRole, QByteArrayLiteral("missing")},
    };
}

void GameListModel::setGames(QVector<GameEntry> newGames)
{
    beginResetModel();
    games = std::move(newGames);
    endResetModel();
    emit countChanged();
}

GameFilterProxyModel::GameFilterProxyModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    connect(this, &QAbstractItemModel::rowsInserted,
        this, &GameFilterProxyModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,
        this, &GameFilterProxyModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,
        this, &GameFilterProxyModel::countChanged);
    connect(this, &QAbstractItemModel::layoutChanged,
        this, &GameFilterProxyModel::countChanged);
}

void GameFilterProxyModel::setFilterText(const QString& text)
{
    if (filterTextValue == text) {
        return;
    }
    filterTextValue = text;
    refreshFilter();
}

void GameFilterProxyModel::setRegionFilter(const QString& region)
{
    if (regionFilterValue == region) {
        return;
    }
    regionFilterValue = region;
    refreshFilter();
}

void GameFilterProxyModel::setLanguageFilter(const QString& language)
{
    if (languageFilterValue == language) {
        return;
    }
    languageFilterValue = language;
    refreshFilter();
}

void GameFilterProxyModel::setStatusFilter(const QString& status)
{
    if (statusFilterValue == status) {
        return;
    }
    statusFilterValue = status;
    refreshFilter();
}

void GameFilterProxyModel::refreshFilter()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    endFilterChange();
#else
    invalidateFilter();
#endif
}

bool GameFilterProxyModel::filterAcceptsRow(int sourceRow,
    const QModelIndex& sourceParent) const
{
    const QAbstractItemModel* model = sourceModel();
    if (model == nullptr) {
        return true;
    }
    const QModelIndex index = model->index(sourceRow, 0, sourceParent);
    const auto value = [model, &index](int role) {
        return model->data(index, role).toString();
    };

    if (!regionFilterValue.isEmpty()
        && !value(GameListModel::RegionRole).contains(
            regionFilterValue, Qt::CaseInsensitive)) {
        return false;
    }
    if (!languageFilterValue.isEmpty()
        && !value(GameListModel::LanguagesRole).contains(
            languageFilterValue, Qt::CaseInsensitive)) {
        return false;
    }
    if (!statusFilterValue.isEmpty()
        && value(GameListModel::StatusRole) != statusFilterValue) {
        return false;
    }

    const QStringList terms = filterTextValue.trimmed().split(
        QLatin1Char(' '), Qt::SkipEmptyParts);
    if (terms.isEmpty()) {
        return true;
    }

    QStringList fields;
    for (const int role : {
             GameListModel::TitleRole,
             GameListModel::PublisherRole,
             GameListModel::DeveloperRole,
             GameListModel::RegionRole,
             GameListModel::LanguagesRole,
             GameListModel::SerialRole,
             GameListModel::PlatformRole,
             GameListModel::StatusRole,
             GameListModel::CrcRole,
             GameListModel::Sha1Role,
             GameListModel::DatabaseNameRole,
             GameListModel::ArchiveEntryRole,
             GameListModel::GenreRole,
             GameListModel::YearRole,
         }) {
        const QString value = model->data(index, role).toString();
        if (!value.isEmpty()) {
            fields.append(value);
        }
    }
    const QString haystack = fields.join(QLatin1Char(' '));
    for (const QString& term : terms) {
        if (!haystack.contains(term, Qt::CaseInsensitive)) {
            return false;
        }
    }
    return true;
}

PlatformListModel::PlatformListModel(QObject* parent) : QAbstractListModel(parent)
{
}

int PlatformListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : platformEntries.size();
}

QVariant PlatformListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= platformEntries.size()) {
        return {};
    }
    const PlatformEntry& entry = platformEntries.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case DisplayNameRole:
        return entry.displayName;
    case IdRole:
        return entry.id;
    case NameRole:
        return entry.name;
    case GamesRole:
        return QVariant::fromValue(static_cast<QObject*>(entry.games));
    case CountRole:
        return entry.count;
    case LibraryPathRole:
        return entry.libraryPath;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlatformListModel::roleNames() const
{
    return {
        {IdRole, QByteArrayLiteral("platformId")},
        {NameRole, QByteArrayLiteral("name")},
        {DisplayNameRole, QByteArrayLiteral("displayName")},
        {GamesRole, QByteArrayLiteral("games")},
        {CountRole, QByteArrayLiteral("count")},
        {LibraryPathRole, QByteArrayLiteral("libraryPath")},
    };
}

void PlatformListModel::setEntries(QVector<PlatformEntry> newEntries)
{
    beginResetModel();
    platformEntries = std::move(newEntries);
    endResetModel();
}

int PlatformListModel::indexOf(const QString& id) const
{
    for (int row = 0; row < platformEntries.size(); ++row) {
        if (platformEntries.at(row).id == id) {
            return row;
        }
    }
    return -1;
}

void PlatformListModel::setEntryCount(const QString& id, int count)
{
    const int row = indexOf(id);
    if (row < 0 || platformEntries.at(row).count == count) {
        return;
    }
    platformEntries[row].count = count;
    const QModelIndex changed = index(row, 0);
    emit dataChanged(changed, changed, {CountRole});
}

void PlatformListModel::setEntryLibraryPath(const QString& id, const QString& path)
{
    const int row = indexOf(id);
    if (row < 0 || platformEntries.at(row).libraryPath == path) {
        return;
    }
    platformEntries[row].libraryPath = path;
    const QModelIndex changed = index(row, 0);
    emit dataChanged(changed, changed, {LibraryPathRole});
}

GameLibrary::GameLibrary(QObject* parent, const QString& databasePath,
    std::unique_ptr<RomInspector> inspector) :
    GameLibrary(parent, databasePath,
        inspector ? singleInspector(std::move(inspector)) : defaultInspectors())
{
}

GameLibrary::GameLibrary(QObject* parent, const QString& databasePath,
    std::vector<std::unique_ptr<RomInspector>> inspectors) :
    QObject(parent),
    romInspector(std::make_unique<CompositeRomInspector>(std::move(inspectors)))
{
    for (const PlatformId platform : allPlatformIds()) {
        auto collection = std::make_unique<PlatformCollection>();
        collection->platform = platform;
        collection->id = QString::fromLatin1(platformKey(platform));
        collection->name = QString::fromLatin1(platformDisplayName(platform));
        collection->displayName = QString::fromLatin1(platformLongName(platform));
        collection->proxy.setSourceModel(&collection->model);
        platformCollections.push_back(std::move(collection));
    }

    QVector<PlatformEntry> entries;
    for (const auto& collection : platformCollections) {
        entries.append({collection->id, collection->name, collection->displayName,
            &collection->proxy, 0, collection->libraryPath});
        PlatformCollection* pointer = collection.get();
        connect(&pointer->proxy, &GameFilterProxyModel::countChanged, this,
            [this, pointer]() {
                platformListModel.setEntryCount(pointer->id, pointer->proxy.count());
                emit countsChanged();
            });
    }
    platformListModel.setEntries(entries);
    connect(&scanWatcher, &QFutureWatcher<ScanResult>::finished,
        this, &GameLibrary::finishScan);

    if (!databasePath.isEmpty()) {
        DatabaseSource source;
        QString error;
        if (source.database.load(databasePath, &error)) {
            source.platformIds = platformIdsOf(source.database);
            databaseSources.push_back(std::move(source));
        } else {
            qWarning() << "Game database not loaded:" << error;
        }
    }
    loadLists();
}

GameLibrary::~GameLibrary()
{
    scanPending = false;
    if (scanHasFuture && scanWatcher.isRunning()) {
        scanWatcher.waitForFinished();
    }
}

QString GameLibrary::databaseSource() const
{
    QStringList labels;
    for (const DatabaseSource& source : databaseSources) {
        const QString label = source.database.sourceLabel();
        if (!label.isEmpty() && !labels.contains(label)) {
            labels.append(label);
        }
    }
    return labels.join(QStringLiteral("; "));
}

QString GameLibrary::databaseVersion() const
{
    QStringList versions;
    for (const DatabaseSource& source : databaseSources) {
        const QString version = source.database.datVersion();
        if (!version.isEmpty() && !versions.contains(version)) {
            versions.append(version);
        }
    }
    return versions.join(QStringLiteral("; "));
}

QString GameLibrary::databaseLicenseUrl() const
{
    for (const DatabaseSource& source : databaseSources) {
        const QString url = source.database.sourceLicenseUrl();
        if (!url.isEmpty()) {
            return url;
        }
    }
    return {};
}

int GameLibrary::databaseCount() const
{
    int total = 0;
    for (const DatabaseSource& source : databaseSources) {
        total += source.database.count();
    }
    return total;
}

GameLibrary::PlatformCollection* GameLibrary::collectionFor(const QString& id) const
{
    for (const auto& collection : platformCollections) {
        if (collection->id == id) {
            return collection.get();
        }
    }
    return nullptr;
}

QVariantList GameLibrary::platformSummaries() const
{
    QVariantList summaries;
    for (const auto& collection : platformCollections) {
        QVariantMap summary;
        summary.insert(QStringLiteral("id"), collection->id);
        summary.insert(QStringLiteral("name"), collection->name);
        summary.insert(QStringLiteral("displayName"), collection->displayName);
        summaries.append(summary);
    }
    return summaries;
}

QAbstractItemModel* GameLibrary::gbGames()
{
    PlatformCollection* collection = collectionFor(QStringLiteral("gb"));
    return collection ? &collection->proxy : nullptr;
}

QAbstractItemModel* GameLibrary::gbcGames()
{
    PlatformCollection* collection = collectionFor(QStringLiteral("gbc"));
    return collection ? &collection->proxy : nullptr;
}

int GameLibrary::gbCount() const
{
    const PlatformCollection* collection = collectionFor(QStringLiteral("gb"));
    return collection ? collection->proxy.count() : 0;
}

int GameLibrary::gbcCount() const
{
    const PlatformCollection* collection = collectionFor(QStringLiteral("gbc"));
    return collection ? collection->proxy.count() : 0;
}

int GameLibrary::totalCount() const
{
    int total = 0;
    for (const auto& collection : platformCollections) {
        total += collection->proxy.count();
    }
    return total;
}

QStringList GameLibrary::platformIds() const
{
    QStringList ids;
    for (const auto& collection : platformCollections) {
        ids.append(collection->id);
    }
    return ids;
}

void GameLibrary::setPaths(const QString& gbPath, const QString& gbcPath)
{
    QHash<QString, QString> paths;
    paths.insert(QStringLiteral("gb"), QDir::cleanPath(gbPath));
    paths.insert(QStringLiteral("gbc"), QDir::cleanPath(gbcPath));
    for (const auto& collection : platformCollections) {
        if (!paths.contains(collection->id)) {
            continue;
        }
        collection->libraryPath = paths.value(collection->id);
        platformListModel.setEntryLibraryPath(collection->id, collection->libraryPath);
    }
    scan();
}

void GameLibrary::setPlatformPaths(const QHash<QString, QString>& paths)
{
    bool changed = false;
    for (const auto& collection : platformCollections) {
        if (!paths.contains(collection->id)) {
            continue;
        }
        const QString path = QDir::cleanPath(paths.value(collection->id));
        if (collection->libraryPath == path) {
            continue;
        }
        collection->libraryPath = path;
        platformListModel.setEntryLibraryPath(collection->id, path);
        changed = true;
    }
    if (changed) {
        scan();
    }
}

QString GameLibrary::platformLibraryPath(const QString& platformId) const
{
    const PlatformCollection* collection = collectionFor(platformId);
    return collection ? collection->libraryPath : QString();
}

void GameLibrary::setFilterText(const QString& text)
{
    if (filterTextValue == text) {
        return;
    }
    filterTextValue = text;
    for (const auto& collection : platformCollections) {
        collection->proxy.setFilterText(text);
    }
    emit filterTextChanged();
    emit filtersChanged();
}

void GameLibrary::setRegionFilter(const QString& region)
{
    if (regionFilterValue == region) {
        return;
    }
    regionFilterValue = region;
    for (const auto& collection : platformCollections) {
        collection->proxy.setRegionFilter(region);
    }
    emit regionFilterChanged();
    emit filtersChanged();
}

void GameLibrary::setLanguageFilter(const QString& language)
{
    if (languageFilterValue == language) {
        return;
    }
    languageFilterValue = language;
    for (const auto& collection : platformCollections) {
        collection->proxy.setLanguageFilter(language);
    }
    emit languageFilterChanged();
    emit filtersChanged();
}

void GameLibrary::setStatusFilter(const QString& status)
{
    if (statusFilterValue == status) {
        return;
    }
    statusFilterValue = status;
    for (const auto& collection : platformCollections) {
        collection->proxy.setStatusFilter(status);
    }
    emit statusFilterChanged();
    emit filtersChanged();
}

bool GameLibrary::isFiltering() const
{
    return !filterTextValue.trimmed().isEmpty() || !regionFilterValue.isEmpty()
        || !languageFilterValue.isEmpty() || !statusFilterValue.isEmpty();
}

void GameLibrary::clearFilters()
{
    setFilterText(QString());
    setRegionFilter(QString());
    setLanguageFilter(QString());
    setStatusFilter(QString());
}

void GameLibrary::refresh()
{
    scan();
}

void GameLibrary::addGame(const QString& path)
{
    const QFileInfo info(path);
    const QString absolute = info.canonicalFilePath().isEmpty()
        ? info.absoluteFilePath()
        : info.canonicalFilePath();
    if (absolute.isEmpty()) {
        return;
    }

    hiddenPaths.removeAll(absolute);
    bool inLibraryFolder = false;
    for (const auto& collection : platformCollections) {
        inLibraryFolder = inLibraryFolder || isUnder(absolute, collection->libraryPath);
    }
    if (!inLibraryFolder && !references.contains(absolute)) {
        references.append(absolute);
    }
    saveLists();
    scan();
}

void GameLibrary::addOpenedGame(const QString& path)
{
    if (!contains(path)) {
        addGame(path);
        return;
    }
    refresh();
}

void GameLibrary::removeGame(const QString& path)
{
    const QFileInfo info(path);
    const QString absolute = info.canonicalFilePath().isEmpty()
        ? info.absoluteFilePath()
        : info.canonicalFilePath();
    if (absolute.isEmpty()) {
        return;
    }

    references.removeAll(absolute);
    bool inLibraryFolder = false;
    for (const auto& collection : platformCollections) {
        inLibraryFolder = inLibraryFolder || isUnder(absolute, collection->libraryPath);
    }
    if (inLibraryFolder) {
        if (!hiddenPaths.contains(absolute)) {
            hiddenPaths.append(absolute);
        }
    }
    saveLists();
    scan();
}

bool GameLibrary::contains(const QString& path) const
{
    const QFileInfo info(path);
    const QString absolute = info.canonicalFilePath().isEmpty()
        ? info.absoluteFilePath()
        : info.canonicalFilePath();
    if (absolute.isEmpty()) {
        return false;
    }

    for (const auto& collection : platformCollections) {
        const GameListModel& model = collection->model;
        for (int row = 0; row < model.count(); ++row) {
            if (model.data(model.index(row), GameListModel::PathRole).toString() == absolute) {
                return true;
            }
        }
    }
    return false;
}

void GameLibrary::loadLists()
{
    references = settings.value(QStringLiteral("library/references")).toStringList();
    hiddenPaths = settings.value(QStringLiteral("library/hidden")).toStringList();
}

void GameLibrary::saveLists()
{
    settings.setValue(QStringLiteral("library/references"), references);
    settings.setValue(QStringLiteral("library/hidden"), hiddenPaths);
    settings.sync();
}

void GameLibrary::scan()
{
    if (!scanHandled || (scanHasFuture && scanWatcher.isRunning())) {
        scanPending = true;
        return;
    }
    startScan();
}

void GameLibrary::startScan()
{
    scanHandled = false;
    scanHasFuture = false;
    scanEntries.clear();
    setLoading(true);

    QSet<QString> seen;
    QStringList pending;
    const auto addPath = [this, &seen, &pending](const QString& path) {
        const QFileInfo info(path);
        const QString absolute = info.canonicalFilePath().isEmpty()
            ? info.absoluteFilePath()
            : info.canonicalFilePath();
        if (absolute.isEmpty() || hiddenPaths.contains(absolute)
            || seen.contains(absolute)) {
            return;
        }
        seen.insert(absolute);

        const qint64 modified = info.lastModified().toMSecsSinceEpoch();
        const auto cached = hashCache.constFind(absolute);
        if (cached != hashCache.constEnd() && cached->size == info.size()
            && cached->modified == modified && cached->valid) {
            scanEntries.insert(absolute,
                makeEntry(absolute, cached->metadata, cached->hash,
                    cached->archiveEntry));
            return;
        }
        pending.append(absolute);
    };

    const auto scanDirectory = [this, &addPath](const QString& root) {
        if (root.isEmpty() || !QDir(root).exists()) {
            return;
        }
        QDirIterator iterator(root, QDir::Files, QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const QString path = iterator.next();
            if (isSupportedRomPath(path, *romInspector)) {
                addPath(path);
            }
        }
    };

    for (const auto& collection : platformCollections) {
        scanDirectory(collection->libraryPath);
    }
    for (const QString& path : std::as_const(references)) {
        addPath(path);
    }

    if (pending.isEmpty()) {
        finishScan();
        return;
    }

    const CompositeRomInspector* inspectorPtr = romInspector.get();
    const std::vector<DatabaseSource>* sourcesPtr = &databaseSources;
    scanHasFuture = true;
    scanWatcher.setFuture(QtConcurrent::mapped(pending,
        [inspectorPtr, sourcesPtr](const QString& path) {
            return scanPath(path, *inspectorPtr, *sourcesPtr);
        }));
}

void GameLibrary::finishScan()
{
    if (scanHandled) {
        return;
    }
    scanHandled = true;

    if (scanHasFuture && scanWatcher.isFinished()
        && scanWatcher.future().isValid()) {
        const QFuture<ScanResult> future = scanWatcher.future();
        for (int index = 0; index < future.resultCount(); ++index) {
            const ScanResult result = future.resultAt(index);
            if (!result.valid) {
                qWarning().noquote() << "Failed to read ROM metadata:"
                                     << result.path << result.error;
                scanEntries.insert(result.path, makeFallbackEntry(result.path));
                continue;
            }

            scanEntries.insert(result.path,
                makeEntry(result.path, result.metadata, result.hash,
                    result.archiveEntry));

            const QFileInfo info(result.path);
            HashCacheEntry cache;
            cache.size = info.size();
            cache.modified = info.lastModified().toMSecsSinceEpoch();
            cache.hash = result.hash;
            cache.metadata = result.metadata;
            cache.archiveEntry = result.archiveEntry;
            cache.valid = true;
            hashCache.insert(result.path, cache);
        }
    }
    scanHasFuture = false;

    QHash<QString, QVector<GameEntry>> gamesByPlatform;
    for (const GameEntry& game : std::as_const(scanEntries)) {
        if (collectionFor(game.platformId) != nullptr) {
            gamesByPlatform[game.platformId].append(game);
        }
    }

    const auto byTitle = [](const GameEntry& left, const GameEntry& right) {
        const int titleOrder = left.title.localeAwareCompare(right.title);
        if (titleOrder != 0) {
            return titleOrder < 0;
        }
        const int regionOrder = left.region.localeAwareCompare(right.region);
        if (regionOrder != 0) {
            return regionOrder < 0;
        }
        return left.databaseName.localeAwareCompare(right.databaseName) < 0;
    };

    for (const auto& collection : platformCollections) {
        QVector<GameEntry> games = gamesByPlatform.value(collection->id);
        std::sort(games.begin(), games.end(), byTitle);
        collection->model.setGames(std::move(games));
    }
    rebuildFilterOptions();
    emit countsChanged();

    if (scanPending) {
        scanPending = false;
        startScan();
        return;
    }
    setLoading(false);
}

void GameLibrary::setLoading(bool value)
{
    if (loadingValue == value) {
        return;
    }
    loadingValue = value;
    emit loadingChanged();
}

void GameLibrary::rebuildFilterOptions()
{
    QSet<QString> regions;
    QSet<QString> languages;
    QSet<QString> statuses;
    for (const GameEntry& game : std::as_const(scanEntries)) {
        for (const QString& region : game.region.split(
                 QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString trimmed = region.trimmed();
            if (!trimmed.isEmpty() && trimmed != QStringLiteral("Unknown")) {
                regions.insert(trimmed);
            }
        }
        for (const QString& language : game.languages.split(
                 QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString trimmed = language.trimmed();
            if (!trimmed.isEmpty()) {
                languages.insert(trimmed);
            }
        }
        if (!game.status.isEmpty()
            && game.status != QStringLiteral("unknown")) {
            statuses.insert(game.status);
        }
    }

    regionOptionsValue = regions.values();
    regionOptionsValue.sort(Qt::CaseInsensitive);
    languageOptionsValue = languages.values();
    languageOptionsValue.sort(Qt::CaseInsensitive);

    statusOptionsValue.clear();
    for (const QString& status : {
             QStringLiteral("official"),
             QStringLiteral("aftermarket"),
             QStringLiteral("unlicensed"),
             QStringLiteral("proto"),
             QStringLiteral("pirate"),
             QStringLiteral("homebrew"),
             QStringLiteral("demo"),
         }) {
        if (statuses.contains(status)) {
            statusOptionsValue.append(status);
        }
    }

    bool reset = false;
    if (!regionFilterValue.isEmpty()
        && !regionOptionsValue.contains(regionFilterValue)) {
        regionFilterValue.clear();
        for (const auto& collection : platformCollections) {
            collection->proxy.setRegionFilter(QString());
        }
        emit regionFilterChanged();
        reset = true;
    }
    if (!languageFilterValue.isEmpty()
        && !languageOptionsValue.contains(languageFilterValue)) {
        languageFilterValue.clear();
        for (const auto& collection : platformCollections) {
            collection->proxy.setLanguageFilter(QString());
        }
        emit languageFilterChanged();
        reset = true;
    }
    if (!statusFilterValue.isEmpty()
        && !statusOptionsValue.contains(statusFilterValue)) {
        statusFilterValue.clear();
        for (const auto& collection : platformCollections) {
            collection->proxy.setStatusFilter(QString());
        }
        emit statusFilterChanged();
        reset = true;
    }
    if (reset) {
        emit filtersChanged();
    }
    emit filterOptionsChanged();
}

void GameLibrary::waitForScan()
{
    while (!scanHandled || (scanHasFuture && scanWatcher.isRunning())) {
        if (scanHasFuture && scanWatcher.isRunning()) {
            scanWatcher.waitForFinished();
        }
        finishScan();
    }
}

GameEntry GameLibrary::makeEntry(const QString& path,
    const RomMetadata& metadata, const RomHash& hash,
    const QString& archiveEntry) const
{
    const QFileInfo info(path);
    GameEntry entry;
    entry.path = info.absoluteFilePath();
    const PlatformId platform = platformForPath(path);
    entry.platform = QString::fromLatin1(platformDisplayName(platform));
    entry.platformId = QString::fromLatin1(platformKey(platform));
    entry.title = info.completeBaseName();
    entry.missing = !info.exists();

    if (entry.missing) {
        entry.publisher = QStringLiteral("Unknown");
        entry.region = QStringLiteral("Unknown");
        return entry;
    }

    applyMetadata(entry, metadata);
    entry.archiveEntry = archiveEntry;
    if (entry.title.isEmpty() && !archiveEntry.isEmpty()) {
        // FC headers carry no title, so an archive entry falls back to its own
        // file name rather than the archive's.
        entry.title = QFileInfo(archiveEntry).completeBaseName();
    }
    if (hash.valid) {
        applyHash(entry, hash);
        applyDatabase(entry, hash);
    }
    finishEntry(entry, info);
    return entry;
}

GameEntry GameLibrary::makeFallbackEntry(const QString& path) const
{
    const QFileInfo info(path);
    GameEntry entry;
    entry.path = info.absoluteFilePath();
    const PlatformId platform = platformForPath(path);
    entry.platform = QString::fromLatin1(platformDisplayName(platform));
    entry.platformId = QString::fromLatin1(platformKey(platform));
    entry.title = info.completeBaseName();
    entry.publisher = QStringLiteral("Unknown");
    entry.region = QStringLiteral("Unknown");
    entry.status = QStringLiteral("unknown");
    entry.missing = !info.exists();
    return entry;
}

PlatformId GameLibrary::platformForPath(const QString& path) const
{
    const std::string suffix = QFileInfo(path).suffix().toLower().toStdString();
    return romInspector->platformForExtension(suffix);
}

void GameLibrary::applyDatabase(GameEntry& entry, const RomHash& hash) const
{
    const DatabaseSource* source = databaseSourceFor(databaseSources, entry.platformId);
    if (source == nullptr) {
        return;
    }
    const RomRecord* record = source->database.find(hash.sha1);
    if (record == nullptr || static_cast<quint64>(record->size) != hash.size) {
        return;
    }

    entry.verified = true;
    entry.official = record->official();
    entry.status = record->status;
    if (!record->title.isEmpty()) {
        entry.title = record->title;
    }
    if (!record->publisher.isEmpty()) {
        entry.publisher = record->publisher;
    }
    if (!record->region.isEmpty()) {
        entry.region = record->region;
    }
    entry.developer = record->developer;
    entry.languages = languageList(record->languages);
    entry.languagesInferred = record->languagesInferred;
    entry.serial = record->serial;
    entry.genre = record->genre;
    entry.year = record->year;
    entry.databaseName = record->name;
}

const GameLibrary::DatabaseSource* GameLibrary::databaseSourceFor(
    const std::vector<DatabaseSource>& sources, const QString& platformId)
{
    for (const DatabaseSource& source : sources) {
        if (source.platformIds.contains(platformId)) {
            return &source;
        }
    }
    return nullptr;
}

ScanResult GameLibrary::scanPath(const QString& path,
    const CompositeRomInspector& inspector,
    const std::vector<DatabaseSource>& sources)
{
    ScanResult result;
    result.path = path;
    try {
        const QFileInfo info(path);
        if (!info.exists()) {
            result.error = QStringLiteral("File missing");
            return result;
        }

        if (RomArchive::isArchivePath(path)) {
            RomArchiveEntry archive;
            QString error;
            if (!RomArchive::read(path, &archive, &error,
                    inspectorExtensions(inspector))) {
                result.error = error;
                return result;
            }
            result.archiveEntry = archive.name;
            const std::vector<uint8_t> romData(archive.data.begin(), archive.data.end());
            const RomProbeResult probe =
                inspector.inspectNamedBuffer(archive.name.toStdString(), romData);
            if (!probe.valid) {
                result.error = QString::fromStdString(probe.error);
                return result;
            }
            result.metadata = probe.metadata;
            const DatabaseSource* source = databaseSourceFor(sources,
                QString::fromLatin1(platformKey(probe.metadata.platform)));
            if (source != nullptr) {
                result.hash = RomDatabase::hashData(archive.data);
            }
        } else {
            const RomProbeResult probe = inspector.inspectFile(path.toStdString());
            if (!probe.valid) {
                result.error = QString::fromStdString(probe.error);
                return result;
            }
            result.metadata = probe.metadata;
            const quint32 fileSize = static_cast<quint32>(info.size());
            // Only hash a file when the database for its platform knows the
            // size; platforms without a snapshot are never hashed.
            const DatabaseSource* source = databaseSourceFor(sources,
                QString::fromLatin1(platformKey(probe.metadata.platform)));
            if (source != nullptr && source->database.hasSize(fileSize)) {
                result.hash = RomDatabase::hashFile(path);
            }
        }
        result.valid = true;
    } catch (const std::exception& error) {
        result.error = QString::fromUtf8(error.what());
    }
    return result;
}

bool GameLibrary::isUnder(const QString& path, const QString& directory)
{
    if (directory.isEmpty()) {
        return false;
    }
    const QString root = QDir::cleanPath(QDir(directory).absolutePath());
    const QString absolute = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    return absolute == root || absolute.startsWith(root + QLatin1Char('/'));
}

}  // namespace qnemu
