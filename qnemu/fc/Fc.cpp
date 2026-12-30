/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/Fc.h"

#include <utility>

#include "qnemu/core/EmulationLoop.h"
#include "qnemu/fc/FcPlatform.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/save/SaveManager.h"
#include "qnemu/sound/SoundInterface.h"

namespace qnemu
{

Fc::Fc(FcRegion region, std::shared_ptr<DisplayInterface> displayInterface,
    std::unique_ptr<SoundInterface> soundInterface,
    std::shared_ptr<InputInterface> inputInterface) :
    currentRegion(region),
    display(std::move(displayInterface)),
    input(std::move(inputInterface)),
    sound(std::move(soundInterface)),
    cartridge(std::make_shared<NesCartridge>())
{
    platform = std::make_unique<FcPlatform>(currentRegion, cartridge, display,
        sound.get(), input);
    loop = std::make_unique<EmulationLoop>(*platform, display);
}

Fc::~Fc()
{
    stop();
    if (saveManager && cartridge) {
        saveManager->save(*cartridge);
    }
    loop.reset();
    saveManager.reset();
    platform.reset();
}

void Fc::prepareCartridgeLoad()
{
    stop();
    if (saveManager && cartridge) {
        saveManager->save(*cartridge);
    }
    saveManager.reset();
}

void Fc::loadCartridge(const char* filePath)
{
    prepareCartridgeLoad();
    cartridge->load(filePath);
    finishCartridgeLoad(filePath);
}

void Fc::loadCartridge(const std::vector<uint8_t>& buffer,
    const std::string& saveIdentity)
{
    prepareCartridgeLoad();
    cartridge->load(buffer);
    finishCartridgeLoad(saveIdentity);
}

void Fc::finishCartridgeLoad(const std::string& saveIdentity)
{
    platform->reset();
    saveManager = std::make_unique<SaveManager>(
        saveDirectory.empty() ? SaveManager::defaultDirectory() : saveDirectory,
        saveIdentity);
    saveManager->load(*cartridge);
    if (sound) {
        sound->flush();
    }
    setPaused(false);
    start();
}

void Fc::start()
{
    if (loop) {
        loop->start();
    }
}

void Fc::stop()
{
    if (loop) {
        loop->stop();
    }
}

void Fc::setPaused(bool value)
{
    if (!loop || loop->isPaused() == value) {
        return;
    }
    if (value && sound) {
        sound->flush();
    }
    loop->setPaused(value);
}

bool Fc::isPaused() const
{
    return loop && loop->isPaused();
}

void Fc::setSoundEnabled(bool enabled)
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

const FcFrameBuffer& Fc::frameBuffer() const
{
    return platform->frameBuffer();
}

std::pair<int, int> Fc::frameSize() const
{
    return platform ? platform->frameSize() : std::pair {256, 240};
}

}  // namespace qnemu
