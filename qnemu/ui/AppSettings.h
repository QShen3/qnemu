/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <QHash>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "qnemu/ui/SystemAccelerometer.h"
#include "qnemu/ui/SystemCamera.h"

namespace qnemu
{

/**
 * Persistent application settings.
 *
 * Global settings cover the UI scale, audio, screenshots and key profiles.
 * Library and save paths are stored per platform so a future console frontend
 * can add more tabs without changing the storage format.
 */
class AppSettings : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString gbLibraryPath READ gbLibraryPath WRITE setGbLibraryPath NOTIFY gbLibraryPathChanged)
    Q_PROPERTY(QString gbcLibraryPath READ gbcLibraryPath WRITE setGbcLibraryPath NOTIFY gbcLibraryPathChanged)
    Q_PROPERTY(QString savePath READ savePath WRITE setSavePath NOTIFY savePathChanged)
    Q_PROPERTY(QString screenshotDirectory READ screenshotDirectory WRITE setScreenshotDirectory NOTIFY screenshotDirectoryChanged)
    Q_PROPERTY(QString screenshotFormat READ screenshotFormat WRITE setScreenshotFormat NOTIFY screenshotFormatChanged)
    Q_PROPERTY(QStringList screenshotFormats READ screenshotFormats CONSTANT)
    Q_PROPERTY(int scalePercent READ scalePercent WRITE setScalePercent NOTIFY scalePercentChanged)
    Q_PROPERTY(bool soundEnabled READ soundEnabled WRITE setSoundEnabled NOTIFY soundEnabledChanged)
    Q_PROPERTY(bool systemAccelerometerAvailable READ systemAccelerometerAvailable CONSTANT)
    Q_PROPERTY(bool useSystemAccelerometer READ useSystemAccelerometer WRITE setUseSystemAccelerometer NOTIFY useSystemAccelerometerChanged)
    Q_PROPERTY(bool systemCameraAvailable READ systemCameraAvailable CONSTANT)
    Q_PROPERTY(bool useSystemCamera READ useSystemCamera WRITE setUseSystemCamera NOTIFY useSystemCameraChanged)
    Q_PROPERTY(QString virtualCameraImage READ virtualCameraImage WRITE setVirtualCameraImage NOTIFY virtualCameraImageChanged)
    Q_PROPERTY(QString dmgOnlyLaunchPlatform READ dmgOnlyLaunchPlatform WRITE setDmgOnlyLaunchPlatform NOTIFY dmgOnlyLaunchPlatformChanged)
    Q_PROPERTY(QString dualModeLaunchPlatform READ dualModeLaunchPlatform WRITE setDualModeLaunchPlatform NOTIFY dualModeLaunchPlatformChanged)

    Q_PROPERTY(QString activeKeyProfile READ activeKeyProfile WRITE setActiveKeyProfile NOTIFY activeKeyProfileChanged)
    Q_PROPERTY(QStringList profileNames READ profileNames NOTIFY keyProfilesChanged)
    Q_PROPERTY(QVariantList keyProfiles READ keyProfiles NOTIFY keyProfilesChanged)
    Q_PROPERTY(QVariantMap activeKeyBindings READ activeKeyBindings NOTIFY activeKeyBindingsChanged)

public:
    explicit AppSettings(QObject* parent = nullptr,
        bool systemAccelerometerAvailable = SystemAccelerometer::available(),
        bool systemCameraAvailable = SystemCamera::available());

    QString gbLibraryPath() const;
    QString gbcLibraryPath() const;
    QString savePath() const { return savePathValue; }
    QString screenshotDirectory() const { return screenshotDirectoryValue; }
    QString screenshotFormat() const { return screenshotFormatValue; }
    QStringList screenshotFormats() const { return screenshotFormatList; }
    int scalePercent() const { return scalePercentValue; }
    bool soundEnabled() const { return soundEnabledValue; }
    bool systemAccelerometerAvailable() const { return systemAccelerometerAvailableValue; }
    bool useSystemAccelerometer() const { return useSystemAccelerometerValue; }
    bool systemCameraAvailable() const { return systemCameraAvailableValue; }
    bool useSystemCamera() const { return useSystemCameraValue; }
    QString virtualCameraImage() const { return virtualCameraImageValue; }
    QString dmgOnlyLaunchPlatform() const { return dmgOnlyLaunchPlatformValue; }
    QString dualModeLaunchPlatform() const { return dualModeLaunchPlatformValue; }

    QString activeKeyProfile() const { return activeKeyProfileValue; }
    QStringList profileNames() const;
    QVariantList keyProfiles() const { return keyProfilesValue; }
    QVariantMap activeKeyBindings() const { return bindingsForProfile(activeKeyProfileValue); }

    void setGbLibraryPath(const QString& value);
    void setGbcLibraryPath(const QString& value);
    /// Generic platform library path API used by the dynamic platform pages.
    Q_INVOKABLE QString libraryPath(const QString& platformId) const;
    Q_INVOKABLE void setLibraryPath(const QString& platformId, const QString& value);
    /// Host-defined launch preference accessors (GB uses "dmgOnly"/"dualMode").
    Q_INVOKABLE QString launchPreference(const QString& key) const;
    Q_INVOKABLE void setLaunchPreference(const QString& key, const QString& value);
    void setSavePath(const QString& value);
    void setScreenshotDirectory(const QString& value);
    void setScreenshotFormat(const QString& value);
    void setScalePercent(int value);
    void setSoundEnabled(bool value);
    void setUseSystemAccelerometer(bool value);
    void setUseSystemCamera(bool value);
    void setVirtualCameraImage(const QString& value);
    void setDmgOnlyLaunchPlatform(const QString& value);
    void setDualModeLaunchPlatform(const QString& value);
    void setActiveKeyProfile(const QString& value);

    /// Per-ROM display names for the three save slots, keyed by save stem.
    QString saveSlotName(const QString& romStem, int slot) const;
    void setSaveSlotName(const QString& romStem, int slot, const QString& name);

    Q_INVOKABLE QString keyName(int key) const;
    Q_INVOKABLE void setKeyBinding(const QString& profile, const QString& button, int key);
    Q_INVOKABLE void addKeyProfile(const QString& name);
    Q_INVOKABLE void removeKeyProfile(const QString& name);

signals:
    void gbLibraryPathChanged();
    void gbcLibraryPathChanged();
    void libraryPathsChanged();
    void savePathChanged();
    void screenshotDirectoryChanged();
    void screenshotFormatChanged();
    void scalePercentChanged();
    void soundEnabledChanged();
    void useSystemAccelerometerChanged();
    void useSystemCameraChanged();
    void virtualCameraImageChanged();
    void dmgOnlyLaunchPlatformChanged();
    void dualModeLaunchPlatformChanged();
    void launchPreferencesChanged();
    void activeKeyProfileChanged();
    void keyProfilesChanged();
    void activeKeyBindingsChanged();

private:
    static QString defaultLibraryPath(const QString& platform);
    static QString defaultSavePath();
    static QString defaultScreenshotPath();
    static QVariantMap defaultBindings();
    static bool isValidLaunchPlatform(const QString& value);

    QVariantMap bindingsForProfile(const QString& name) const;
    int profileIndex(const QString& name) const;
    void loadKeyProfiles();
    void saveKeyProfiles();
    void ensureKeyProfile();

    QSettings settings;
    QHash<QString, QString> libraryPathsValue;
    QString savePathValue;
    QString screenshotDirectoryValue;
    QString screenshotFormatValue;
    QStringList screenshotFormatList;
    int scalePercentValue = 200;
    bool soundEnabledValue = true;
    bool systemAccelerometerAvailableValue = false;
    bool useSystemAccelerometerValue = false;
    bool systemCameraAvailableValue = false;
    bool useSystemCameraValue = false;
    QString virtualCameraImageValue;
    QString dmgOnlyLaunchPlatformValue = QStringLiteral("gb");
    QString dualModeLaunchPlatformValue = QStringLiteral("gbc");

    QVariantList keyProfilesValue;
    QString activeKeyProfileValue;
};

}  // namespace qnemu
