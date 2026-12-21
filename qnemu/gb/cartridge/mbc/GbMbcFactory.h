/* 
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbAccelerometerState.h"
#include "qnemu/gb/cartridge/mbc/GbCameraState.h"
#include "qnemu/gb/cartridge/mbc/GbHuc3Speaker.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactoryInterface.h"
#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"
#include "qnemu/gb/infrared/GbInfraredLink.h"

namespace qnemu
{

class GbMbcFactory : public GbMbcFactoryInterface
{
    public:
        explicit GbMbcFactory(std::shared_ptr<AccelerometerState> accelerometer = nullptr,
            std::shared_ptr<GbHuc3Speaker> huc3Speaker = nullptr,
            std::shared_ptr<GbInfraredLink> infraredLink = nullptr,
            std::shared_ptr<CameraState> camera = nullptr) :
            accelerometer(accelerometer ? std::move(accelerometer)
                                        : std::make_shared<AccelerometerState>()),
            huc3Speaker(huc3Speaker ? std::move(huc3Speaker)
                                    : std::make_shared<GbHuc3Speaker>()),
            infraredLink(std::move(infraredLink)),
            camera(camera ? std::move(camera) : std::make_shared<CameraState>())
        {
        }
        ~GbMbcFactory() override = default;

        std::unique_ptr<GbMbcInterface> create(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
            std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type) const override;

    private:
        std::shared_ptr<AccelerometerState> accelerometer;
        std::shared_ptr<GbHuc3Speaker> huc3Speaker;
        std::shared_ptr<GbInfraredLink> infraredLink;
        std::shared_ptr<CameraState> camera;
};

}  // namespace qnemu

