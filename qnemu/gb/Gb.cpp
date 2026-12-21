/*
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <memory>
#include <utility>

#include "qnemu/core/EmulationLoop.h"
#include "qnemu/display/DisplayInterface.h"
#include "qnemu/gb/Gb.h"
#include "qnemu/gb/cartridge/GbCartridge.h"
#include "qnemu/gb/cartridge/mbc/GbHuc3Speaker.h"
#include "qnemu/gb/platform/GameBoyPlatform.h"
#include "qnemu/gb/platform/PlatformFactory.h"
#include "qnemu/input/InputInterface.h"
#include "qnemu/save/SaveManager.h"

namespace qnemu
{

Gb::Gb(GbPlatform platformKind,
        std::shared_ptr<DisplayInterface> displayInterface,
        std::unique_ptr<SoundInterface> soundInterface,
        std::shared_ptr<InputInterface> inputInterface,
        std::shared_ptr<GbSerialLink> serialLink,
        std::shared_ptr<GbInfraredLink> infraredLink) :
    display(std::move(displayInterface)),
    input(std::move(inputInterface)),
    accelerometer(std::make_shared<AccelerometerState>()),
    camera(std::make_shared<CameraState>()),
    huc3Speaker(std::make_shared<GbHuc3Speaker>()),
    mbcFactory(accelerometer, huc3Speaker, infraredLink, camera)
{
    sound = soundInterface.get();
    cartridge = std::make_shared<GbCartridge>(mbcFactory);
    platform = createPlatform(platformKind, cartridge, display, std::move(soundInterface),
        input, std::move(serialLink), std::move(infraredLink), huc3Speaker);
    loop = std::make_unique<EmulationLoop>(*platform, display);
    if (input) {
        input->setAccelerometerCallback(
            [state = accelerometer](float x, float y) { state->set(x, y); });
        input->setCameraCallback(
            [state = camera](const std::vector<uint8_t>& pixels) { state->setImage(pixels); });
    }
}

Gb::~Gb()
{
    stop();
    if (saveManager && cartridge) {
        saveManager->save(*cartridge);
    }
    loop.reset();
    saveManager.reset();

    // The platform wires the host input callbacks to its joypad.  Tear it
    // down before clearing the callbacks so the captures are always valid.
    platform.reset();
    if (input) {
        input->setButtonPressCallback({});
        input->setButtonReleaseCallback({});
        input->setAccelerometerCallback({});
        input->setCameraCallback({});
    }
}

void Gb::prepareCartridgeLoad()
{
    stop();
    if (saveManager && cartridge) {
        saveManager->save(*cartridge);
    }
    saveManager.reset();
}

void Gb::loadCartridge(const char* filePath)
{
    prepareCartridgeLoad();
    cartridge->load(filePath);
    finishCartridgeLoad(filePath);
}

void Gb::loadCartridge(const std::vector<uint8_t>& buffer,
    const std::string& saveIdentity)
{
    prepareCartridgeLoad();
    cartridge->load(buffer);
    finishCartridgeLoad(saveIdentity);
}

void Gb::finishCartridgeLoad(const std::string& saveIdentity)
{
    // Stop any cartridge tone left over from the previous ROM.
    huc3Speaker->reset();

    // The platform owns its boot ROM and reset sequence.  CGB hardware starts
    // in CGB mode even for DMG-only cartridges; its boot ROM selects the
    // per-game compatibility palette and switches to DMG mode through KEY0.
    // DMG uses Bootix and SGB uses qnemu's clean-room header-forwarding ROM.
    platform->reset(cartridge->cartridgeHeader());

    saveManager = std::make_unique<SaveManager>(
        saveDirectory.empty() ? SaveManager::defaultDirectory() : saveDirectory, saveIdentity);
    saveManager->load(*cartridge);

    setPaused(false);
    start();
}

void Gb::start()
{
    if (loop) {
        loop->start();
    }
}

void Gb::stop()
{
    if (loop) {
        loop->stop();
    }
}

void Gb::setPaused(bool value)
{
    if (!loop || loop->isPaused() == value) {
        return;
    }
    if (value && sound) {
        sound->flush();
    }
    loop->setPaused(value);
}

bool Gb::isPaused() const
{
    return loop && loop->isPaused();
}

void Gb::setSoundEnabled(bool enabled)
{
    if (!sound) {
        return;
    }
    if (enabled) {
        sound->enable();
    } else {
        sound->disable();
    }
}

bool Gb::isCgbMode() const
{
    return platform && platform->isCgbMode();
}

const FrameBuffer& Gb::frameBuffer() const
{
    return platform->frameBuffer();
}

std::pair<int, int> Gb::frameSize() const
{
    return platform ? platform->frameSize() : std::pair {160, 144};
}

}  // namespace qnemu
