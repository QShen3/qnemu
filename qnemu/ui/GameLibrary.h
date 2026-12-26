/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <QAbstractItemModel>
#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QVector>
#include <memory>
#include <vector>

#include "qnemu/core/CompositeRomInspector.h"
#include "qnemu/core/PlatformId.h"
#include "qnemu/core/RomInspector.h"
#include "qnemu/ui/RomDatabase.h"

namespace qnemu
{

struct GameEntry
{
    QString title;
    QString publisher;
    QString developer;
    QString region;
    QString languages;
    QString serial;
    QString genre;
    QString databaseName;
    QString archiveEntry;
    QString crc32;
    QString sha1;
    QString path;
    QString platform;
    QString platformId;
    QString status;
    int year = 0;
    bool languagesInferred = false;
    bool official = false;
    bool verified = false;
    bool missing = false;
};

struct ScanResult
{
    QString path;
    RomMetadata metadata;
    RomHash hash;
    QString archiveEntry;
    QString error;
    bool valid = false;
};

class GameListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role
    {
        TitleRole = Qt::UserRole + 1,
        PublisherRole,
        DeveloperRole,
        RegionRole,
        LanguagesRole,
        LanguagesInferredRole,
        SerialRole,
        PathRole,
        PlatformRole,
        PlatformIdRole,
        StatusRole,
        OfficialRole,
        VerifiedRole,
        CrcRole,
        Sha1Role,
        DatabaseNameRole,
        ArchiveEntryRole,
        GenreRole,
        YearRole,
        MissingRole,
    };

    explicit GameListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return games.size(); }
    void setGames(QVector<GameEntry> newGames);

signals:
    void countChanged();

private:
    QVector<GameEntry> games;
};

/**
 * Case-insensitive text search plus region/language/status filters.
 *
 * Search terms are space-separated and every term must match the combined
 * metadata; region and language match within comma-separated values, while
 * status is an exact code match.
 */
class GameFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit GameFilterProxyModel(QObject* parent = nullptr);

    void setFilterText(const QString& text);
    void setRegionFilter(const QString& region);
    void setLanguageFilter(const QString& language);
    void setStatusFilter(const QString& status);
    int count() const { return rowCount(); }

signals:
    void countChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    void refreshFilter();

    QString filterTextValue;
    QString regionFilterValue;
    QString languageFilterValue;
    QString statusFilterValue;
};

struct PlatformEntry
{
    QString id;
    QString name;
    QString displayName;
    QAbstractItemModel* games = nullptr;
    int count = 0;
    QString libraryPath;
};

/// QML-facing list of configured platform collections (GB, GBC, ...).
class PlatformListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role
    {
        IdRole = Qt::UserRole + 1,
        NameRole,
        DisplayNameRole,
        GamesRole,
        CountRole,
        LibraryPathRole,
    };

    explicit PlatformListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setEntries(QVector<PlatformEntry> newEntries);
    void setEntryCount(const QString& id, int count);
    void setEntryLibraryPath(const QString& id, const QString& path);

private:
    int indexOf(const QString& id) const;

    QVector<PlatformEntry> platformEntries;
};

/**
 * Per-platform ROM library.
 *
 * Files under the configured platform directories are scanned directly.
 * ROMs opened from outside those directories are kept as references, so the
 * user does not have to copy their collection into an app-managed folder.
 *
 * The scan runs on Qt's thread pool; the UI keeps showing a loading state
 * until the metadata results are merged back on the GUI thread.
 */
class GameLibrary : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* platforms READ platforms CONSTANT)
    Q_PROPERTY(QVariantList platformSummaries READ platformSummaries CONSTANT)
    Q_PROPERTY(QAbstractItemModel* gbGames READ gbGames CONSTANT)
    Q_PROPERTY(QAbstractItemModel* gbcGames READ gbcGames CONSTANT)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int gbCount READ gbCount NOTIFY countsChanged)
    Q_PROPERTY(int gbcCount READ gbcCount NOTIFY countsChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText
        NOTIFY filterTextChanged)
    Q_PROPERTY(QStringList regionOptions READ regionOptions
        NOTIFY filterOptionsChanged)
    Q_PROPERTY(QStringList languageOptions READ languageOptions
        NOTIFY filterOptionsChanged)
    Q_PROPERTY(QStringList statusOptions READ statusOptions
        NOTIFY filterOptionsChanged)
    Q_PROPERTY(QString regionFilter READ regionFilter WRITE setRegionFilter
        NOTIFY regionFilterChanged)
    Q_PROPERTY(QString languageFilter READ languageFilter WRITE setLanguageFilter
        NOTIFY languageFilterChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter
        NOTIFY statusFilterChanged)
    Q_PROPERTY(bool filtering READ isFiltering NOTIFY filtersChanged)
    Q_PROPERTY(QString databaseSource READ databaseSource CONSTANT)
    Q_PROPERTY(QString databaseVersion READ databaseVersion CONSTANT)
    Q_PROPERTY(QString databaseLicenseUrl READ databaseLicenseUrl CONSTANT)
    Q_PROPERTY(int databaseCount READ databaseCount CONSTANT)

public:
    explicit GameLibrary(QObject* parent = nullptr,
        const QString& databasePath = QStringLiteral(":/data/romdb.json"),
        std::unique_ptr<RomInspector> romInspector = nullptr);
    /// Registers several platform inspectors; the library routes by extension.
    GameLibrary(QObject* parent, const QString& databasePath,
        std::vector<std::unique_ptr<RomInspector>> romInspectors);
    ~GameLibrary() override;

    QAbstractItemModel* platforms() { return &platformListModel; }
    QVariantList platformSummaries() const;
    QAbstractItemModel* gbGames();
    QAbstractItemModel* gbcGames();
    int gbCount() const;
    int gbcCount() const;
    int totalCount() const;
    QStringList platformIds() const;
    bool isLoading() const { return loadingValue; }
    QString filterText() const { return filterTextValue; }
    void setFilterText(const QString& text);
    QStringList regionOptions() const { return regionOptionsValue; }
    QStringList languageOptions() const { return languageOptionsValue; }
    QStringList statusOptions() const { return statusOptionsValue; }
    QString regionFilter() const { return regionFilterValue; }
    QString languageFilter() const { return languageFilterValue; }
    QString statusFilter() const { return statusFilterValue; }
    bool isFiltering() const;
    void setRegionFilter(const QString& region);
    void setLanguageFilter(const QString& language);
    void setStatusFilter(const QString& status);
    Q_INVOKABLE void clearFilters();
    /// Aggregated over every loaded database snapshot.
    QString databaseSource() const;
    QString databaseVersion() const;
    QString databaseLicenseUrl() const;
    int databaseCount() const;

    /// Compatibility helper for the fixed GB/GBC tests and callers.
    void setPaths(const QString& gbPath, const QString& gbcPath);
    /// Desktop/QML platform path map keyed by platform id ("gb", "gbc", ...).
    void setPlatformPaths(const QHash<QString, QString>& paths);
    QString platformLibraryPath(const QString& platformId) const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void addGame(const QString& path);
    Q_INVOKABLE void addOpenedGame(const QString& path);
    Q_INVOKABLE void removeGame(const QString& path);
    Q_INVOKABLE bool contains(const QString& path) const;

    /// Block until the current (and any queued) scan has been merged.  Used by
    /// tests and headless callers that do not run an event loop.
    void waitForScan();

signals:
    void countsChanged();
    void loadingChanged();
    void filterTextChanged();
    void regionFilterChanged();
    void languageFilterChanged();
    void statusFilterChanged();
    void filterOptionsChanged();
    void filtersChanged();

private:
    struct HashCacheEntry
    {
        qint64 size = 0;
        qint64 modified = 0;
        RomHash hash;
        RomMetadata metadata;
        QString archiveEntry;
        bool valid = false;
    };

    /// One database snapshot plus the platform ids its records belong to.
    struct DatabaseSource
    {
        RomDatabase database;
        QSet<QString> platformIds;
    };

    void loadLists();
    void saveLists();
    void scan();
    void startScan();
    void finishScan();
    void setLoading(bool value);
    void rebuildFilterOptions();
    GameEntry makeEntry(const QString& path, const RomMetadata& metadata,
        const RomHash& hash, const QString& archiveEntry) const;
    GameEntry makeFallbackEntry(const QString& path) const;
    PlatformId platformForPath(const QString& path) const;
    void applyDatabase(GameEntry& entry, const RomHash& hash) const;
    static bool isUnder(const QString& path, const QString& directory);
    static ScanResult scanPath(const QString& path,
        const CompositeRomInspector& inspector,
        const std::vector<DatabaseSource>& sources);
    static const DatabaseSource* databaseSourceFor(
        const std::vector<DatabaseSource>& sources, const QString& platformId);

    struct PlatformCollection
    {
        PlatformId platform = PlatformId::gameBoy;
        QString id;
        QString name;
        QString displayName;
        GameListModel model;
        GameFilterProxyModel proxy;
        QString libraryPath;
    };
    PlatformCollection* collectionFor(const QString& id) const;

    std::vector<std::unique_ptr<PlatformCollection>> platformCollections;
    PlatformListModel platformListModel;
    std::vector<DatabaseSource> databaseSources;
    std::unique_ptr<CompositeRomInspector> romInspector;
    QFutureWatcher<ScanResult> scanWatcher;
    QMap<QString, GameEntry> scanEntries;
    QHash<QString, HashCacheEntry> hashCache;
    QStringList references;
    QStringList hiddenPaths;
    QString filterTextValue;
    QString regionFilterValue;
    QString languageFilterValue;
    QString statusFilterValue;
    QStringList regionOptionsValue;
    QStringList languageOptionsValue;
    QStringList statusOptionsValue;
    QSettings settings;
    bool loadingValue = false;
    bool scanPending = false;
    bool scanHandled = true;
    bool scanHasFuture = false;
};

}  // namespace qnemu
