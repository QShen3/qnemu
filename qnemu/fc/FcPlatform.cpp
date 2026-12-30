/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/FcPlatform.h"

#include <utility>

#include "qnemu/display/FcFrameBuffer.h"
#include "qnemu/fc/apu/NesApu.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/cpu/NesCpu.h"
#include "qnemu/fc/mmu/NesMmu.h"
#include "qnemu/fc/ppu/NesPpu.h"
#include "qnemu/input/InputInterface.h"

namespace qnemu
{

FcPlatform::FcPlatform(FcRegion region, std::shared_ptr<NesCartridge> cartridge,
    std::shared_ptr<DisplayInterface> display, SoundInterface* sound,
    std::shared_ptr<InputInterface> input) :
    region_(region),
    cartridge_(std::move(cartridge)),
    display_(std::move(display)),
    input_(std::move(input)),
    sound_(sound)
{
    ppu_ = std::make_unique<NesPpu>(display_, *cartridge_);
    ppu_->setRegion(region_);
    apu_ = std::make_unique<NesApu>();
    mmu_ = std::make_unique<NesMmu>(*ppu_, *apu_, *cartridge_,
        controller1_, controller2_, region_);
    cpu_ = std::make_unique<NesCpu>(*mmu_);

    if (input_) {
        input_->setButtonPressCallback([this](InputButton button) {
            controller1_.setButtonState(button, true);
        });
        input_->setButtonReleaseCallback([this](InputButton button) {
            controller1_.setButtonState(button, false);
        });
    }
}

FcPlatform::~FcPlatform()
{
    if (input_) {
        input_->setButtonPressCallback({});
        input_->setButtonReleaseCallback({});
    }
}

void FcPlatform::reset()
{
    mmu_->setRegion(region_);
    mmu_->reset();
    cpu_->reset();
}

void FcPlatform::step()
{
    cpu_->step();
}

uint64_t FcPlatform::frameCount() const
{
    return ppu_->frameCount();
}

const FcFrameBuffer& FcPlatform::frameBuffer() const
{
    return ppu_->frameBuffer();
}

}  // namespace qnemu
