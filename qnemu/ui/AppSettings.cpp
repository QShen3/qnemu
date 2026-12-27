/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <utility>

#include <QtCore/QByteArray>
#include <QtCore/QDir>
#include <QtCore/QStandardPaths>
#include <QtCore/Qt>
#include <QtGui/QImageWriter>
#include <QtGui/QKeySequence>

#include "qnemu/ui/AppSettings.h"
#include "qnemu/core/PlatformId.h"
#include "qnemu/ui/SystemAccelerometer.h"

namespace qnemu
{

namespace
{

QString makeDirectory(const QString& path)
{
    if (!path.isEmpty()) {
        QDir().mkpath(path);
    }
    return path;
}

QString saveNameKey(const QString& romStem)
{
    // Keep QSettings keys free of slashes and other separators.
    return QString::fromLatin1(romStem.toUtf8().toBase64(
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString saveSlotKey(int slot)
{
    switch (slot) {
    case 0:
        return QStringLiteral("game");
    case 1:
        return QStringLiteral("link1");
    case 2:
        return QStringLiteral("link2");
    default:
        return QStringLiteral("link3");
    }
}

QString librarySettingsKey(const QString& platformId)
{
    // Keep the historical keys for GB/GBC so existing settings files migrate
    // without any conversion; new platforms use paths/<id>Library.
    if (platformId == QStringLiteral("gb")) {
        return QStringLiteral("paths/gbLibrary");
    }
    if (platformId == QStringLiteral("gbc")) {
        return QStringLiteral("paths/gbcLibrary");
    }
    return QStringLiteral("paths/%1Library").arg(platformId);
}

}  // namespace

AppSettings::AppSettings(QObject* parent, bool systemAccelerometerAvailable,
    bool systemCameraAvailable) : QObject(parent)
{
    const QList<QByteArray> formats = QImageWriter::supportedImageFormats();
    for (const QByteArray& format : formats) {
        const QString name = QString::fromLatin1(format).toLower();
        if (!name.isEmpty() && !screenshotFormatList.contains(name)) {
            screenshotFormatList.append(name);
        }
    }
    screenshotFormatList.sort();

    settings.beginGroup(QStringLiteral("paths"));
    for (const PlatformId platform : allPlatformIds()) {
        const QString id = QString::fromLatin1(platformKey(platform));
        QString path = settings.value(librarySettingsKey(id).mid(6)).toString();
        if (path.isEmpty()) {
            path = defaultLibraryPath(QString::fromLatin1(platformDisplayName(platform)));
        }
        libraryPathsValue.insert(id, path);
    }
    savePathValue = settings.value(QStringLiteral("save")).toString();
    settings.endGroup();

    for (const QString& path : std::as_const(libraryPathsValue)) {
        makeDirectory(path);
    }
    if (savePathValue.isEmpty()) {
        savePathValue = defaultSavePath();
    }
    makeDirectory(savePathValue);

    settings.beginGroup(QStringLiteral("screenshot"));
    screenshotDirectoryValue = settings.value(QStringLiteral("directory")).toString();
    screenshotFormatValue = settings.value(QStringLiteral("format")).toString().toLower();
    settings.endGroup();
    if (screenshotDirectoryValue.isEmpty()) {
        screenshotDirectoryValue = defaultScreenshotPath();
    }
    makeDirectory(screenshotDirectoryValue);
    if (!screenshotFormatList.contains(screenshotFormatValue)) {
        screenshotFormatValue = screenshotFormatList.contains(QStringLiteral("png"))
            ? QStringLiteral("png")
            : screenshotFormatList.value(0);
    }

    scalePercentValue = std::clamp(settings.value(QStringLiteral("ui/scalePercent"), 200).toInt(),
        100, 200);
    soundEnabledValue = settings.value(QStringLiteral("audio/enabled"), true).toBool();
    systemAccelerometerAvailableValue = systemAccelerometerAvailable;
    useSystemAccelerometerValue = systemAccelerometerAvailableValue
        && settings.value(QStringLiteral("accelerometer/useSystem"), true).toBool();
    systemCameraAvailableValue = systemCameraAvailable;
    useSystemCameraValue = systemCameraAvailableValue
        && settings.value(QStringLiteral("camera/useSystem"), true).toBool();
    virtualCameraImageValue = settings.value(QStringLiteral("camera/virtualImage")).toString();
    dmgOnlyLaunchPlatformValue = settings.value(QStringLiteral("platforms/launch/dmgOnly"))
                                     .toString()
                                     .toLower();
    if (!isValidLaunchPlatform(dmgOnlyLaunchPlatformValue)) {
        dmgOnlyLaunchPlatformValue = QStringLiteral("gb");
    }
    dualModeLaunchPlatformValue = settings.value(QStringLiteral("platforms/launch/dualMode"))
                                      .toString()
                                      .toLower();
    if (!isValidLaunchPlatform(dualModeLaunchPlatformValue)) {
        dualModeLaunchPlatformValue = QStringLiteral("gbc");
    }
    loadKeyProfiles();
}

QString AppSettings::defaultLibraryPath(const QString& platform)
{
#ifdef Q_OS_ANDROID
    // Scoped storage makes the public Documents folder unwritable without
    // permissions; use the app's external files directory so ROMs can still
    // be copied in over USB/adb without root.
    QString documents = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (documents.isEmpty()) {
        documents = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    if (documents.isEmpty()) {
        documents = QDir::homePath();
    }
    return QDir(QDir(documents).filePath(QStringLiteral("QNEmu/Library")))
        .filePath(platform);
#else
    QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documents.isEmpty()) {
        documents = QDir::homePath();
    }
    return QDir(QDir(documents).filePath(QStringLiteral("QNEmu/Library")))
        .filePath(platform);
#endif
}

QString AppSettings::defaultSavePath()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.qnemu");
    }
    return QDir(base).filePath(QStringLiteral("saves"));
}

QString AppSettings::defaultScreenshotPath()
{
#ifdef Q_OS_ANDROID
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    if (base.isEmpty()) {
        base = QDir::homePath();
    }
    return QDir(base).filePath(QStringLiteral("QNEmu"));
#else
    QString base = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    if (base.isEmpty()) {
        base = QDir::homePath();
    }
    return QDir(base).filePath(QStringLiteral("QNEmu"));
#endif
}

bool AppSettings::isValidLaunchPlatform(const QString& value)
{
    return value == QStringLiteral("gb") || value == QStringLiteral("sgb")
        || value == QStringLiteral("gbc");
}

QVariantMap AppSettings::defaultBindings()
{
    return {
        {QStringLiteral("up"), static_cast<int>(Qt::Key_W)},
        {QStringLiteral("down"), static_cast<int>(Qt::Key_S)},
        {QStringLiteral("left"), static_cast<int>(Qt::Key_A)},
        {QStringLiteral("right"), static_cast<int>(Qt::Key_D)},
        {QStringLiteral("a"), static_cast<int>(Qt::Key_J)},
        {QStringLiteral("b"), static_cast<int>(Qt::Key_K)},
        {QStringLiteral("select"), static_cast<int>(Qt::Key_2)},
        {QStringLiteral("start"), static_cast<int>(Qt::Key_3)},
        {QStringLiteral("tiltLeft"), static_cast<int>(Qt::Key_Left)},
        {QStringLiteral("tiltRight"), static_cast<int>(Qt::Key_Right)},
        {QStringLiteral("tiltUp"), static_cast<int>(Qt::Key_Up)},
        {QStringLiteral("tiltDown"), static_cast<int>(Qt::Key_Down)},
    };
}

QString AppSettings::gbLibraryPath() const
{
    return libraryPath(QStringLiteral("gb"));
}

QString AppSettings::gbcLibraryPath() const
{
    return libraryPath(QStringLiteral("gbc"));
}

QString AppSettings::libraryPath(const QString& platformId) const
{
    return libraryPathsValue.value(platformId);
}

void AppSettings::setLibraryPath(const QString& platformId, const QString& value)
{
    const auto platform = platformFromKey(platformId.toStdString());
    if (!platform) {
        return;
    }
    const QString id = QString::fromLatin1(platformKey(*platform));
    const QString path = makeDirectory(QDir::cleanPath(value));
    if (path.isEmpty() || path == libraryPathsValue.value(id)) {
        return;
    }
    libraryPathsValue.insert(id, path);
    settings.setValue(librarySettingsKey(id), path);
    if (*platform == PlatformId::gameBoy) {
        emit gbLibraryPathChanged();
    } else if (*platform == PlatformId::gameBoyColor) {
        emit gbcLibraryPathChanged();
    }
    emit libraryPathsChanged();
}

void AppSettings::setGbLibraryPath(const QString& value)
{
    setLibraryPath(QStringLiteral("gb"), value);
}

void AppSettings::setGbcLibraryPath(const QString& value)
{
    setLibraryPath(QStringLiteral("gbc"), value);
}

void AppSettings::setSavePath(const QString& value)
{
    const QString path = makeDirectory(QDir::cleanPath(value));
    if (path.isEmpty() || path == savePathValue) {
        return;
    }
    savePathValue = path;
    settings.setValue(QStringLiteral("paths/save"), path);
    emit savePathChanged();
}

QString AppSettings::saveSlotName(const QString& romStem, int slot) const
{
    if (romStem.isEmpty() || slot < 0 || slot > 3) {
        return {};
    }
    return settings.value(QStringLiteral("saveNames/%1/%2")
            .arg(saveNameKey(romStem), saveSlotKey(slot)))
        .toString();
}

void AppSettings::setSaveSlotName(const QString& romStem, int slot, const QString& name)
{
    if (romStem.isEmpty() || slot < 0 || slot > 3) {
        return;
    }
    const QString key = QStringLiteral("saveNames/%1/%2")
        .arg(saveNameKey(romStem), saveSlotKey(slot));
    const QString trimmed = name.trimmed().left(40);
    if (trimmed.isEmpty()) {
        settings.remove(key);
    } else {
        settings.setValue(key, trimmed);
    }
    settings.sync();
}

void AppSettings::setScreenshotDirectory(const QString& value)
{
    const QString path = makeDirectory(QDir::cleanPath(value));
    if (path.isEmpty() || path == screenshotDirectoryValue) {
        return;
    }
    screenshotDirectoryValue = path;
    settings.setValue(QStringLiteral("screenshot/directory"), path);
    emit screenshotDirectoryChanged();
}

void AppSettings::setScreenshotFormat(const QString& value)
{
    const QString format = value.toLower();
    if (!screenshotFormatList.contains(format) || format == screenshotFormatValue) {
        return;
    }
    screenshotFormatValue = format;
    settings.setValue(QStringLiteral("screenshot/format"), format);
    emit screenshotFormatChanged();
}

void AppSettings::setScalePercent(int value)
{
    const int clamped = std::clamp(value, 100, 200);
    if (clamped == scalePercentValue) {
        return;
    }
    scalePercentValue = clamped;
    settings.setValue(QStringLiteral("ui/scalePercent"), clamped);
    emit scalePercentChanged();
}

void AppSettings::setSoundEnabled(bool value)
{
    if (value == soundEnabledValue) {
        return;
    }
    soundEnabledValue = value;
    settings.setValue(QStringLiteral("audio/enabled"), value);
    emit soundEnabledChanged();
}

void AppSettings::setUseSystemAccelerometer(bool value)
{
    if (!systemAccelerometerAvailableValue || value == useSystemAccelerometerValue) {
        return;
    }
    useSystemAccelerometerValue = value;
    settings.setValue(QStringLiteral("accelerometer/useSystem"), value);
    emit useSystemAccelerometerChanged();
}

void AppSettings::setUseSystemCamera(bool value)
{
    if (!systemCameraAvailableValue || value == useSystemCameraValue) {
        return;
    }
    useSystemCameraValue = value;
    settings.setValue(QStringLiteral("camera/useSystem"), value);
    emit useSystemCameraChanged();
}

void AppSettings::setVirtualCameraImage(const QString& value)
{
    const QString path = value.trimmed();
    if (path == virtualCameraImageValue) {
        return;
    }
    virtualCameraImageValue = path;
    settings.setValue(QStringLiteral("camera/virtualImage"), path);
    emit virtualCameraImageChanged();
}

QString AppSettings::launchPreference(const QString& key) const
{
    if (key == QStringLiteral("dmgOnly")) {
        return dmgOnlyLaunchPlatformValue;
    }
    if (key == QStringLiteral("dualMode")) {
        return dualModeLaunchPlatformValue;
    }
    return settings.value(QStringLiteral("platforms/launch/%1").arg(key)).toString();
}

void AppSettings::setLaunchPreference(const QString& key, const QString& value)
{
    if (key == QStringLiteral("dmgOnly")) {
        setDmgOnlyLaunchPlatform(value);
        return;
    }
    if (key == QStringLiteral("dualMode")) {
        setDualModeLaunchPlatform(value);
        return;
    }
    const QString trimmed = value.trimmed();
    if (key.isEmpty() || trimmed.isEmpty()
        || settings.value(QStringLiteral("platforms/launch/%1").arg(key)).toString() == trimmed) {
        return;
    }
    settings.setValue(QStringLiteral("platforms/launch/%1").arg(key), trimmed);
    emit launchPreferencesChanged();
}

void AppSettings::setDmgOnlyLaunchPlatform(const QString& value)
{
    const QString platform = value.toLower();
    if (!isValidLaunchPlatform(platform) || platform == dmgOnlyLaunchPlatformValue) {
        return;
    }
    dmgOnlyLaunchPlatformValue = platform;
    settings.setValue(QStringLiteral("platforms/launch/dmgOnly"), platform);
    emit dmgOnlyLaunchPlatformChanged();
    emit launchPreferencesChanged();
}

void AppSettings::setDualModeLaunchPlatform(const QString& value)
{
    const QString platform = value.toLower();
    if (!isValidLaunchPlatform(platform) || platform == dualModeLaunchPlatformValue) {
        return;
    }
    dualModeLaunchPlatformValue = platform;
    settings.setValue(QStringLiteral("platforms/launch/dualMode"), platform);
    emit dualModeLaunchPlatformChanged();
    emit launchPreferencesChanged();
}

QString AppSettings::keyName(int key) const
{
    if (key == 0) {
        return QStringLiteral("—");
    }
    return QKeySequence(key).toString(QKeySequence::NativeText);
}

QStringList AppSettings::profileNames() const
{
    QStringList names;
    for (const QVariant& profile : keyProfilesValue) {
        const QString name = profile.toMap().value(QStringLiteral("name")).toString();
        if (!name.isEmpty()) {
            names.append(name);
        }
    }
    return names;
}

QVariantMap AppSettings::bindingsForProfile(const QString& name) const
{
    QVariantMap bindings = defaultBindings();
    const int index = profileIndex(name);
    if (index >= 0) {
        const QVariantMap stored = keyProfilesValue.at(index)
            .toMap().value(QStringLiteral("bindings")).toMap();
        for (auto it = stored.constBegin(); it != stored.constEnd(); ++it) {
            bindings.insert(it.key(), it.value());
        }
    }
    return bindings;
}

int AppSettings::profileIndex(const QString& name) const
{
    for (int i = 0; i < keyProfilesValue.size(); ++i) {
        if (keyProfilesValue.at(i).toMap().value(QStringLiteral("name")).toString() == name) {
            return i;
        }
    }
    return -1;
}

void AppSettings::setActiveKeyProfile(const QString& value)
{
    if (value.isEmpty() || profileIndex(value) < 0 || value == activeKeyProfileValue) {
        return;
    }
    activeKeyProfileValue = value;
    saveKeyProfiles();
    emit activeKeyProfileChanged();
    emit activeKeyBindingsChanged();
}

void AppSettings::setKeyBinding(const QString& profile, const QString& button, int key)
{
    const int index = profileIndex(profile);
    if (index < 0 || button.isEmpty()) {
        return;
    }

    QVariantMap entry = keyProfilesValue.at(index).toMap();
    QVariantMap bindings = entry.value(QStringLiteral("bindings")).toMap();
    bindings.insert(button, key);
    entry.insert(QStringLiteral("bindings"), bindings);
    keyProfilesValue[index] = entry;
    saveKeyProfiles();
    emit keyProfilesChanged();
    if (profile == activeKeyProfileValue) {
        emit activeKeyBindingsChanged();
    }
}

void AppSettings::addKeyProfile(const QString& name)
{
    const QString profileName = name.trimmed();
    if (profileName.isEmpty() || profileIndex(profileName) >= 0) {
        return;
    }

    keyProfilesValue.append(QVariantMap {
        {QStringLiteral("name"), profileName},
        {QStringLiteral("bindings"), bindingsForProfile(activeKeyProfileValue)},
    });
    activeKeyProfileValue = profileName;
    saveKeyProfiles();
    emit keyProfilesChanged();
    emit activeKeyProfileChanged();
    emit activeKeyBindingsChanged();
}

void AppSettings::removeKeyProfile(const QString& name)
{
    if (keyProfilesValue.size() <= 1) {
        return;
    }
    const int index = profileIndex(name);
    if (index < 0) {
        return;
    }

    keyProfilesValue.removeAt(index);
    if (activeKeyProfileValue == name) {
        activeKeyProfileValue = profileNames().value(0);
        emit activeKeyProfileChanged();
        emit activeKeyBindingsChanged();
    }
    saveKeyProfiles();
    emit keyProfilesChanged();
}

void AppSettings::loadKeyProfiles()
{
    settings.beginGroup(QStringLiteral("keys"));
    keyProfilesValue = settings.value(QStringLiteral("profiles")).toList();
    activeKeyProfileValue = settings.value(QStringLiteral("activeProfile")).toString();
    settings.endGroup();

    ensureKeyProfile();
}

void AppSettings::saveKeyProfiles()
{
    settings.setValue(QStringLiteral("keys/profiles"), keyProfilesValue);
    settings.setValue(QStringLiteral("keys/activeProfile"), activeKeyProfileValue);
}

void AppSettings::ensureKeyProfile()
{
    if (keyProfilesValue.isEmpty()) {
        keyProfilesValue.append(QVariantMap {
            {QStringLiteral("name"), QStringLiteral("Default")},
            {QStringLiteral("bindings"), defaultBindings()},
        });
    }

    if (profileIndex(activeKeyProfileValue) < 0) {
        activeKeyProfileValue = profileNames().value(0);
    }
}

}  // namespace qnemu
