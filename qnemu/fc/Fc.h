/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "qnemu/core/EmulatorSession.h"
#include "qnemu/display/DisplayInterface.h"
#include "qnemu/display/FcFrameBuffer.h"
#include "qnemu/fc/FcRegion.h"

namespace qnemu
{

class EmulationLoop;
class FcPlatform;
class InputInterface;
class NesCartridge;
class SaveManager;
class SoundInterface;

/**
 * Complete FC (NES) system session.
 *
 * Mirrors Gb: the host supplies display/audio/input, while Fc owns the
 * cartridge, platform, emulation loop and battery save service.  Qt only
 * enters through SaveManager (linked privately), keeping the device libraries
 * Qt-free.
 */
class Fc final : public EmulatorSession
{
public:
    Fc(FcRegion region, std::shared_ptr<DisplayInterface> display,
        std::unique_ptr<SoundInterface> sound,
        std::shared_ptr<InputInterface> input = nullptr);
    ~Fc() override;

    Fc(const Fc&) = delete;
    Fc& operator=(const Fc&) = delete;

    void loadCartridge(const char* filePath);
    /// Load a ROM image already in memory.  `saveIdentity` names the save file.
    void loadCartridge(const std::vector<uint8_t>& buffer,
        const std::string& saveIdentity);

    void stop() override;
    void setPaused(bool paused) override;
    bool isPaused() const override;
    void setSoundEnabled(bool enabled) override;

    void setSaveDirectory(std::string directory) { saveDirectory = std::move(directory); }

    const FcFrameBuffer& frameBuffer() const;
    std::pair<int, int> frameSize() const override;
    FcRegion region() const { return currentRegion; }

private:
    void prepareCartridgeLoad();
    void finishCartridgeLoad(const std::string& saveIdentity);
    void start();

    FcRegion currentRegion;
    std::shared_ptr<DisplayInterface> display;
    std::shared_ptr<InputInterface> input;
    std::unique_ptr<SoundInterface> sound;
    std::shared_ptr<NesCartridge> cartridge;
    std::unique_ptr<FcPlatform> platform;
    std::unique_ptr<EmulationLoop> loop;
    std::unique_ptr<SaveManager> saveManager;
    std::string saveDirectory;
};

}  // namespace qnemu
