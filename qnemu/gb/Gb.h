/*
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>


#include "qnemu/core/EmulatorSession.h"
#include "qnemu/display/DisplayInterface.h"
#include "qnemu/display/FrameBuffer.h"
#include "qnemu/gb/GbPlatform.h"
#include "qnemu/gb/cartridge/GbCartridgeInterface.h"
#include "qnemu/gb/cartridge/mbc/GbAccelerometerState.h"
#include "qnemu/gb/cartridge/mbc/GbCameraState.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactory.h"
#include "qnemu/gb/infrared/GbInfraredLink.h"
#include "qnemu/gb/serial/GbSerialLink.h"
#include "qnemu/input/InputInterface.h"
#include "qnemu/sound/SoundInterface.h"

namespace qnemu
{

class EmulationLoop;
class GameBoyPlatform;
class SaveManager;

/**
 * Complete Game Boy system.
 *
 * The host supplies the display, audio sink and optional input backend, so
 * this class and the `gb` library stay independent of Qt.  The display is
 * shared because the GUI keeps ownership of the window while the emulation
 * thread renders into it.
 */
class Gb : public EmulatorSession
{
public:
    Gb(GbPlatform platformKind,
        std::shared_ptr<DisplayInterface> display,
        std::unique_ptr<SoundInterface> sound,
        std::shared_ptr<InputInterface> input = nullptr,
        std::shared_ptr<GbSerialLink> serialLink = nullptr,
        std::shared_ptr<GbInfraredLink> infraredLink = nullptr);
    ~Gb() override;

    Gb(const Gb&) = delete;
    Gb& operator=(const Gb&) = delete;

    void loadCartridge(const char* filePath);
    /// Load a ROM image already in memory.  `saveIdentity` is used for the
    /// save-file stem; for archives this is the archive path.
    void loadCartridge(const std::vector<uint8_t>& buffer,
        const std::string& saveIdentity);
    void stop() override;

    /// True when the loaded cartridge is running through the CGB hardware path.
    bool isCgbMode() const;
    void setPaused(bool paused) override;
    bool isPaused() const override;

    void setSaveDirectory(std::string directory) { saveDirectory = std::move(directory); }
    void setSoundEnabled(bool enabled) override;

    const FrameBuffer& frameBuffer() const;

    /// Native output size: 160x144 for GB/GBC, 256x224 for SGB.
    std::pair<int, int> frameSize() const override;

private:
    void prepareCartridgeLoad();
    void finishCartridgeLoad(const std::string& saveIdentity);
    void start();

    std::shared_ptr<GbCartridgeInterface> cartridge;
    std::unique_ptr<GameBoyPlatform> platform;
    std::unique_ptr<EmulationLoop> loop;
    SoundInterface* sound = nullptr;
    std::shared_ptr<DisplayInterface> display;
    std::shared_ptr<InputInterface> input;
    std::shared_ptr<AccelerometerState> accelerometer;
    std::shared_ptr<CameraState> camera;
    std::shared_ptr<GbHuc3Speaker> huc3Speaker;
    const GbMbcFactory mbcFactory;
    std::unique_ptr<SaveManager> saveManager;
    std::string saveDirectory;
};

}  // namespace qnemu
