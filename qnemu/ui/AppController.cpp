/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <QtCore/QByteArray>
#include <QtCore/QDateTime>
#include <QtCore/QDebug>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QSet>
#include <QtCore/QVariantMap>
#include <QtGui/QImage>

#include "qnemu/ui/AppController.h"
#include "qnemu/ui/EmulatorItem.h"
#include "qnemu/ui/RomArchive.h"
#include "qnemu/ui/SavePaths.h"
#include "qnemu/ui/SaveSlotService.h"
#include "qnemu/display/DisplayInterface.h"
#include "qnemu/input/InputInterface.h"
#include "qnemu/sound/DefaultSound.h"

namespace qnemu
{

namespace
{

bool sameFile(const QString& left, const QString& right)
{
    if (left.isEmpty() || right.isEmpty()) {
        return false;
    }
    const QFileInfo leftInfo(left);
    const QFileInfo rightInfo(right);
    const QString leftPath = leftInfo.canonicalFilePath().isEmpty()
        ? leftInfo.absoluteFilePath()
        : leftInfo.canonicalFilePath();
    const QString rightPath = rightInfo.canonicalFilePath().isEmpty()
        ? rightInfo.absoluteFilePath()
        : rightInfo.canonicalFilePath();
    return leftPath == rightPath;
}

}  // namespace

AppController::AppController(std::unique_ptr<SessionHost> host,
    std::optional<std::string> cliPlatformOverride, QObject* parent) :
    QObject(parent),
    sessionHost(std::move(host)),
    platformOverride(std::move(cliPlatformOverride))
{
    if (!sessionHost) {
        throw std::invalid_argument("SessionHost is required");
    }
    settingsValue = new AppSettings(this);
    libraryValue = new GameLibrary(this);
    saveSlotService = std::make_unique<SaveSlotService>(*settingsValue);
    saveSlotService->setBlockedReasonProvider([this](const QString& romPath) {
        if (linkActiveValue) {
            return QStringLiteral("link");
        }
        if (game && sameFile(romPath, currentRomPath)) {
            return QStringLiteral("game");
        }
        return QString();
    });
    const auto syncLibraryPaths = [this]() {
        QHash<QString, QString> paths;
        for (const QString& id : libraryValue->platformIds()) {
            paths.insert(id, settingsValue->libraryPath(id));
        }
        libraryValue->setPlatformPaths(paths);
    };
    syncLibraryPaths();
    connect(settingsValue, &AppSettings::libraryPathsChanged,
        this, syncLibraryPaths);
    connect(settingsValue, &AppSettings::scalePercentChanged, this, &AppController::scaleFactorChanged);
    connect(settingsValue, &AppSettings::soundEnabledChanged, this, [this]() {
        if (game) {
            game->setSoundEnabled(settingsValue->soundEnabled());
        }
    });
    const auto launchPlatformChanged = [this]() {
        if (game && !currentFixedLaunchPlatform) {
            setStatusText(QStringLiteral("Launch platform changed; reopen the game to apply."));
        }
    };
    connect(settingsValue, &AppSettings::launchPreferencesChanged,
        this, launchPlatformChanged);
    connect(settingsValue, &AppSettings::activeKeyBindingsChanged, this, &AppController::applyKeyBindings);
    connect(settingsValue, &AppSettings::activeKeyProfileChanged, this, &AppController::applyKeyBindings);
    connect(settingsValue, &AppSettings::useSystemAccelerometerChanged, this, &AppController::applyKeyBindings);
    connect(settingsValue, &AppSettings::useSystemCameraChanged, this, &AppController::applyCameraSettings);
    connect(settingsValue, &AppSettings::virtualCameraImageChanged, this, &AppController::applyCameraSettings);
}

AppController::~AppController()
{
    shutdown();
}

void AppController::shutdown()
{
    stopLink();
    if (displayItem) {
        displayItem->setCameraActive(false);
    }
    game.reset();
    displayItem = nullptr;
    linkDisplayItems = {};
    currentSaveSlotValue = 0;
    setCurrentRomPath(QString());
    currentFixedLaunchPlatform = false;
    setFrameSize(160, 144);
    pausedValue = false;
    if (showingGameValue) {
        showingGameValue = false;
        emit showingGameChanged();
    }
}

double AppController::scaleFactor() const
{
    return settingsValue->scalePercent() / 100.0;
}

void AppController::setFrameSize(int width, int height)
{
    if (width == frameWidthValue && height == frameHeightValue) {
        return;
    }
    frameWidthValue = width;
    frameHeightValue = height;
    emit frameSizeChanged();
}

void AppController::attachDisplay(QObject* item)
{
    displayItem = qobject_cast<EmulatorItem*>(item);
    applyKeyBindings();
    applyCameraSettings();
}

void AppController::attachLinkDisplay(int slot, QObject* item)
{
    if (slot < 0 || slot >= linkPlayerLimit) {
        return;
    }
    linkDisplayItems.at(slot) = qobject_cast<EmulatorItem*>(item);
    applyKeyBindings();
    applyCameraSettings();
}

void AppController::openRom(const QUrl& url)
{
    if (!displayItem || !url.isLocalFile()) {
        return;
    }
    openGamePath(url.toLocalFile(), 0);
}

void AppController::openGameWithSave(const QString& path, int slot)
{
    if (!displayItem || path.isEmpty() || slot < 0 || slot >= saveSlotCount) {
        return;
    }
    if (game && sameFile(path, currentRomPath) && currentSaveSlotValue == slot) {
        resume();
        showGame();
        return;
    }
    openGamePath(path, slot);
}

void AppController::openGamePath(const QString& path, int slot)
{
    if (!displayItem || path.isEmpty() || slot < 0 || slot >= saveSlotCount) {
        return;
    }

    stopLink();
    closeCurrentGame();

    try {
        auto loaded = loadGame(path, displayItem, saveDirectoryForSlot(slot));
        game = std::move(loaded.session);
        currentSaveSlotValue = slot;
        currentFixedLaunchPlatform = loaded.fixedLaunchPlatform;
        const auto [frameWidth, frameHeight] = game->frameSize();
        setFrameSize(frameWidth, frameHeight);
        setCurrentRomPath(path);
        libraryValue->addOpenedGame(path);

        QString title = loaded.displayName;
        if (slot != 0) {
            title += QStringLiteral(" - ") + saveSlotLabel(path, slot);
        }
        setWindowTitle(title + QStringLiteral(" - QNEmu"));
        setStatusText(tr("Loaded %1 (%2)")
            .arg(loaded.displayName, saveSlotLabel(path, slot)));
        showGame();
        emit hasGameChanged();
    } catch (const std::exception& error) {
        if (displayItem) {
            displayItem->setCameraActive(false);
        }
        qWarning().noquote() << "Failed to load ROM:" << error.what();
        currentSaveSlotValue = 0;
        currentFixedLaunchPlatform = false;
        setCurrentRomPath(QString());
        setFrameSize(160, 144);
        setWindowTitle(QStringLiteral("QNEmu"));
        setStatusText(QStringLiteral("Failed to load ROM: ") + error.what());
        if (showingGameValue) {
            showingGameValue = false;
            emit showingGameChanged();
        }
    }
}

void AppController::closeGame()
{
    if (!game) {
        return;
    }
    closeCurrentGame();
    setStatusText(tr("Game closed; save data flushed"));
}

void AppController::renameSaveSlot(const QString& romPath, int slot, const QString& name)
{
    const SaveSlotResult result =
        saveSlotService->renameSaveSlot(romPath, slot, name);
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
}

void AppController::openLinkGame(const QUrl& first, const QUrl& second)
{
    if (!first.isLocalFile() || !second.isLocalFile()) {
        return;
    }

    const QString firstPath = first.toLocalFile();
    const QString secondPath = second.toLocalFile();
    // The simple entry point (CLI) keeps normal saves for both players.  Two
    // copies of the same ROM would resolve to one file, so give the second
    // player its own persistent link save.
    const int secondSlot =
        linkSavePath(firstPath, 0) == linkSavePath(secondPath, 0) ? 2 : 0;
    startLinkGamePair(firstPath, secondPath, 0, secondSlot);
}

void AppController::startLinkGamePair(const QString& firstPath,
    const QString& secondPath, int firstSaveSlot, int secondSaveSlot)
{
    startLinkGame(QStringList {firstPath, secondPath},
        QVariantList {firstSaveSlot, secondSaveSlot});
}

void AppController::startLinkGame(const QStringList& paths,
    const QVariantList& saveSlots)
{
    if (paths.size() < 2 || paths.size() > linkPlayerLimit
        || paths.size() != saveSlots.size()) {
        return;
    }

    for (int player = 0; player < paths.size(); ++player) {
        const int slot = saveSlots.at(player).toInt();
        if (!linkDisplayItems.at(player) || paths.at(player).isEmpty()
            || slot < 0 || slot >= saveSlotCount) {
            return;
        }
    }

    QSet<QString> usedSavePaths;
    for (int player = 0; player < paths.size(); ++player) {
        const QString savePath =
            linkSavePath(paths.at(player), saveSlots.at(player).toInt());
        if (usedSavePaths.contains(savePath)) {
            setStatusText(tr("Link Play needs a different save file for each player"));
            return;
        }
        usedSavePaths.insert(savePath);
    }

    stopLink();
    closeCurrentGame();

    try {
        std::array<QString, linkPlayerLimit> titles;
        std::vector<SessionLoadRequest> requests;
        requests.reserve(static_cast<std::size_t>(paths.size()));
        for (int player = 0; player < paths.size(); ++player) {
            SessionLoadRequest request = makeLoadRequest(paths.at(player),
                linkDisplayItems.at(player),
                saveDirectoryForSlot(saveSlots.at(player).toInt()));
            titles.at(player) = QString::fromStdString(request.displayName);
            requests.push_back(std::move(request));
        }

        SessionLinkRequest linkRequest;
        linkRequest.players = std::move(requests);
        linkRequest.infrared = false;
        linkRequest.context = sessionContext();
        std::vector<LoadedSession> loadedSessions =
            sessionHost->loadLink(std::move(linkRequest));
        if (loadedSessions.size() != static_cast<std::size_t>(paths.size())) {
            throw std::runtime_error("Link session count mismatch");
        }

        for (int player = 0; player < paths.size(); ++player) {
            if (!loadedSessions[player].session) {
                throw std::runtime_error("No emulation session created");
            }
            linkDisplayItems.at(player)->setCameraActive(
                loadedSessions[player].cameraActive);
            linkSystems.at(player) = std::move(loadedSessions[player].session);
            linkTitles.at(player) = titles.at(player);
            libraryValue->addOpenedGame(paths.at(player));
        }
        linkPlayerCountValue = paths.size();
        linkActiveValue = true;
        linkPausedValue = false;
        emit linkPlayerCountChanged();
        emit linkTitlesChanged();
        emit linkPausedChanged();
        emit linkActiveChanged();

        setStatusText(tr("Link play started (%1 players)").arg(paths.size()));
    } catch (const std::exception& error) {
        stopLink();
        qWarning().noquote() << "Failed to start link play:" << error.what();
        setStatusText(QStringLiteral("Failed to start link play: ") + error.what());
    }
}

void AppController::startInfraredGame(const QStringList& paths,
    const QVariantList& saveSlots)
{
    if (paths.size() != 2 || saveSlots.size() != 2) {
        return;
    }
    for (int player = 0; player < 2; ++player) {
        const int slot = saveSlots.at(player).toInt();
        if (!linkDisplayItems.at(player) || paths.at(player).isEmpty()
            || slot < 0 || slot >= saveSlotCount) {
            return;
        }
    }

    if (linkSavePath(paths.at(0), saveSlots.at(0).toInt())
        == linkSavePath(paths.at(1), saveSlots.at(1).toInt())) {
        setStatusText(tr("Infrared link needs a different save file for each player"));
        return;
    }

    stopLink();
    closeCurrentGame();

    try {
        std::array<QString, 2> titles;
        std::vector<SessionLoadRequest> requests;
        for (int player = 0; player < 2; ++player) {
            SessionLoadRequest request = makeLoadRequest(paths.at(player),
                linkDisplayItems.at(player),
                saveDirectoryForSlot(saveSlots.at(player).toInt()));
            titles.at(player) = QString::fromStdString(request.displayName);
            requests.push_back(std::move(request));
        }

        SessionLinkRequest linkRequest;
        linkRequest.players = std::move(requests);
        linkRequest.infrared = true;
        linkRequest.context = sessionContext();
        std::vector<LoadedSession> loadedSessions =
            sessionHost->loadLink(std::move(linkRequest));
        if (loadedSessions.size() != 2) {
            throw std::runtime_error("Infrared link needs two players");
        }
        for (int player = 0; player < 2; ++player) {
            if (!loadedSessions[player].session) {
                throw std::runtime_error("No emulation session created");
            }
            linkDisplayItems.at(player)->setCameraActive(
                loadedSessions[player].cameraActive);
            linkSystems.at(player) = std::move(loadedSessions[player].session);
            linkTitles.at(player) = titles.at(player);
        }
        linkPlayerCountValue = 2;
        linkInfraredValue = true;
        linkActiveValue = true;
        linkPausedValue = false;
        emit linkInfraredChanged();
        emit linkPlayerCountChanged();
        emit linkTitlesChanged();
        emit linkPausedChanged();
        emit linkActiveChanged();

        libraryValue->addOpenedGame(paths.at(0));
        libraryValue->addOpenedGame(paths.at(1));
        setStatusText(tr("Infrared link started"));
    } catch (const std::exception& error) {
        stopLink();
        qWarning().noquote() << "Failed to start infrared link:" << error.what();
        const QString message = QString::fromUtf8(error.what());
        setStatusText(message
                == QStringLiteral("Infrared link requires CGB-capable or HuC1/HuC3 games")
            ? message
            : QStringLiteral("Failed to start infrared link: ") + message);
    }
}

QVariantList AppController::saveSlots(const QString& romPath) const
{
    return saveSlotService->saveSlots(romPath);
}

QString AppController::saveDataBlockedReason(const QString& romPath) const
{
    return saveSlotService->saveDataBlockedReason(romPath);
}

bool AppController::copySave(const QString& romPath, int fromSlot, int toSlot)
{
    const SaveSlotResult result =
        saveSlotService->copySave(romPath, fromSlot, toSlot);
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

bool AppController::deleteSave(const QString& romPath, int slot)
{
    const SaveSlotResult result = saveSlotService->deleteSave(romPath, slot);
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

bool AppController::backupSave(const QString& romPath, int slot)
{
    const SaveSlotResult result = saveSlotService->backupSave(romPath, slot);
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

bool AppController::importSave(const QString& romPath, int slot, const QUrl& source)
{
    if (!source.isLocalFile()) {
        return false;
    }
    const SaveSlotResult result =
        saveSlotService->importSave(romPath, slot, source.toLocalFile());
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

bool AppController::exportSave(const QString& romPath, int slot, const QUrl& target)
{
    if (!target.isLocalFile()) {
        return false;
    }
    const SaveSlotResult result =
        saveSlotService->exportSave(romPath, slot, target.toLocalFile());
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

QVariantList AppController::saveBackups(const QString& romPath) const
{
    return saveSlotService->saveBackups(romPath);
}

bool AppController::restoreBackup(const QString& romPath, const QString& backupPath,
    int targetSlot)
{
    const SaveSlotResult result =
        saveSlotService->restoreBackup(romPath, backupPath, targetSlot);
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

bool AppController::deleteBackup(const QString& romPath, const QString& backupPath)
{
    const SaveSlotResult result =
        saveSlotService->deleteBackup(romPath, backupPath);
    if (!result.message.isEmpty()) {
        setStatusText(result.message);
    }
    return result.ok;
}

QString AppController::linkSavePath(const QString& romPath, int slot) const
{
    return saveSlotService->linkSavePath(romPath, slot);
}

void AppController::stopLink()
{
    const bool wasActive = linkActiveValue;
    bool hadTitles = false;
    for (const QString& title : linkTitles) {
        hadTitles = hadTitles || !title.isEmpty();
    }

    for (auto& system : linkSystems) {
        system.reset();
    }
    for (EmulatorItem* item : linkDisplayItems) {
        if (item) {
            item->setCameraActive(false);
        }
    }
    for (QString& title : linkTitles) {
        title.clear();
    }
    linkActiveValue = false;

    if (linkPausedValue) {
        linkPausedValue = false;
        emit linkPausedChanged();
    }
    if (linkInfraredValue) {
        linkInfraredValue = false;
        emit linkInfraredChanged();
    }
    if (linkPlayerCountValue != 2) {
        linkPlayerCountValue = 2;
        emit linkPlayerCountChanged();
    }
    if (wasActive) {
        emit linkActiveChanged();
    }
    if (hadTitles) {
        emit linkTitlesChanged();
    }
}

void AppController::toggleLinkPause()
{
    if (!linkActiveValue) {
        return;
    }

    linkPausedValue = !linkPausedValue;
    for (auto& system : linkSystems) {
        if (system) {
            system->setPaused(linkPausedValue);
        }
    }
    emit linkPausedChanged();
}

SessionLoadContext AppController::sessionContext() const
{
    SessionLoadContext context;
    context.launchOverride = platformOverride;
    for (const std::string& key : sessionHost->launchPreferenceKeys()) {
        context.preferences.emplace(key,
            settingsValue->launchPreference(QString::fromStdString(key)).toStdString());
    }
    return context;
}

SessionLoadRequest AppController::makeLoadRequest(const QString& path,
    EmulatorItem* item, const QString& saveDirectory) const
{
    if (!item) {
        throw std::runtime_error("No display attached");
    }

    SessionLoadRequest request;
    request.romPath = path.toStdString();
    request.romExtension = QFileInfo(path).suffix().toLower().toStdString();
    request.saveIdentity = path.toStdString();
    request.saveDirectory = saveDirectory.toStdString();
    request.display = std::shared_ptr<DisplayInterface>(item,
        [](DisplayInterface*) {});
    request.input = std::shared_ptr<InputInterface>(item,
        [](InputInterface*) {});
    request.sound = std::make_unique<DefaultSound>();
    request.soundEnabled = settingsValue->soundEnabled();
    request.displayName = QFileInfo(path).fileName().toStdString();
    if (RomArchive::isArchivePath(path)) {
        QStringList extensions;
        for (const std::string& extension : sessionHost->romExtensions()) {
            extensions.append(QString::fromStdString(extension));
        }
        RomArchiveEntry archive;
        QString error;
        if (!RomArchive::read(path, &archive, &error, extensions)) {
            throw std::runtime_error(error.toStdString());
        }
        request.fromMemory = true;
        request.romData.assign(archive.data.begin(), archive.data.end());
        // The archive path says nothing about the console; the entry name does.
        request.romExtension = QFileInfo(archive.name).suffix().toLower().toStdString();
        request.displayName += " / " + archive.name.toStdString();
    }
    return request;
}

AppController::LoadedGame AppController::loadGame(const QString& path,
    EmulatorItem* item, const QString& saveDirectory)
{
    SessionLoadRequest request = makeLoadRequest(path, item, saveDirectory);
    const QString displayName = QString::fromStdString(request.displayName);
    try {
        LoadedSession loaded = sessionHost->load(std::move(request), sessionContext());
        if (!loaded.session) {
            throw std::runtime_error("No emulation session created");
        }
        item->setCameraActive(loaded.cameraActive);
        return {std::move(loaded.session), displayName, loaded.fixedLaunchPlatform};
    } catch (...) {
        item->setCameraActive(false);
        throw;
    }
}

void AppController::closeCurrentGame()
{
    if (!game) {
        return;
    }

    game.reset();
    if (displayItem) {
        displayItem->setCameraActive(false);
    }
    currentSaveSlotValue = 0;
    currentFixedLaunchPlatform = false;
    setCurrentRomPath(QString());
    setFrameSize(160, 144);
    pausedValue = false;
    emit pausedChanged();
    emit hasGameChanged();
    if (showingGameValue) {
        showingGameValue = false;
        emit showingGameChanged();
    }
}

QString AppController::saveDirectoryForSlot(int slot) const
{
    return saveSlotService->saveDirectoryForSlot(slot);
}

QString AppController::saveSlotLabel(const QString& romPath, int slot) const
{
    return saveSlotService->saveSlotLabel(romPath, slot);
}

void AppController::openGame(const QString& path)
{
    if (game && sameFile(path, currentRomPath)) {
        const bool wasPaused = pausedValue;
        if (wasPaused) {
            resume();
            setStatusText(QStringLiteral("Resumed ")
                + QFileInfo(currentRomPath).fileName());
        }
        showGame();
        return;
    }
    openRom(QUrl::fromLocalFile(path));
}

void AppController::addGame(const QUrl& url)
{
    if (!url.isLocalFile()) {
        return;
    }
    libraryValue->addGame(url.toLocalFile());
    setStatusText(QStringLiteral("Added to library: ") + QFileInfo(url.toLocalFile()).fileName());
}

void AppController::removeGame(const QString& path)
{
    libraryValue->removeGame(path);
    setStatusText(QStringLiteral("Removed from library: ") + QFileInfo(path).fileName());
}

void AppController::refreshLibrary()
{
    libraryValue->refresh();
    setStatusText(QStringLiteral("Library refreshed"));
}

void AppController::showLibrary()
{
    if (linkActiveValue) {
        stopLink();
    }
    if (!showingGameValue) {
        return;
    }
    showingGameValue = false;
    const bool hadGame = game != nullptr;
    setPaused(true);
    if (hadGame) {
        setStatusText(QStringLiteral("Paused"));
    }
    emit showingGameChanged();
}

void AppController::showGame()
{
    if (!game) {
        return;
    }
    showingGameValue = true;
    emit showingGameChanged();
}

void AppController::togglePause()
{
    setPaused(!pausedValue);
}

void AppController::pause()
{
    setPaused(true);
}

void AppController::resume()
{
    setPaused(false);
}

void AppController::setPaused(bool value)
{
    if (!game || value == pausedValue) {
        return;
    }
    pausedValue = value;
    game->setPaused(value);
    emit pausedChanged();
}

void AppController::setCurrentRomPath(const QString& path)
{
    QString normalized;
    if (!path.isEmpty()) {
        const QFileInfo info(path);
        normalized = info.canonicalFilePath().isEmpty()
            ? info.absoluteFilePath()
            : info.canonicalFilePath();
    }
    if (currentRomPath == normalized) {
        return;
    }
    currentRomPath = normalized;
    emit currentGamePathChanged();
}

QString AppController::localPath(const QUrl& url) const
{
    return url.toLocalFile();
}

bool AppController::takeScreenshot()
{
    if (!game) {
        return false;
    }

    const QString directory = settingsValue->screenshotDirectory();
    QDir().mkpath(directory);
    const QString format = settingsValue->screenshotFormat();
    const QString baseName = currentRomPath.isEmpty()
        ? QStringLiteral("screenshot")
        : QFileInfo(currentRomPath).completeBaseName();
    const QString fileName = baseName + QLatin1Char('-')
        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))
        + QLatin1Char('.') + format;
    const QString path = QDir(directory).filePath(fileName);

    const QImage image = displayItem->snapshot();
    if (image.isNull()) {
        setStatusText(QStringLiteral("No frame available for screenshot"));
        return false;
    }

    const QByteArray formatBytes = format.toUpper().toLatin1();
    const bool saved = image.save(path, formatBytes.constData());
    setStatusText(saved
        ? QStringLiteral("Screenshot saved: ") + path
        : QStringLiteral("Failed to save screenshot"));
    return saved;
}

void AppController::applyKeyBindings()
{
    if (displayItem) {
        displayItem->setKeyBindings(settingsValue->activeKeyBindings());
        displayItem->setSystemAccelerometerEnabled(settingsValue->useSystemAccelerometer());
    }
    for (EmulatorItem* item : linkDisplayItems) {
        if (item) {
            item->setKeyBindings(settingsValue->activeKeyBindings());
            item->setSystemAccelerometerEnabled(settingsValue->useSystemAccelerometer());
        }
    }
}

void AppController::applyCameraSettings()
{
    const bool useSystemCamera = settingsValue->useSystemCamera();
    const QString imagePath = settingsValue->virtualCameraImage();
    if (displayItem) {
        displayItem->setCameraSettings(useSystemCamera, imagePath);
    }
    for (EmulatorItem* item : linkDisplayItems) {
        if (item) {
            item->setCameraSettings(useSystemCamera, imagePath);
        }
    }
}

void AppController::setWindowTitle(const QString& newTitle)
{
    if (title == newTitle) {
        return;
    }
    title = newTitle;
    emit windowTitleChanged();
}

void AppController::setStatusText(const QString& newStatus)
{
    if (status == newStatus) {
        return;
    }
    status = newStatus;
    emit statusTextChanged();
}

}  // namespace qnemu
