/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/core/EmulationLoop.h"

#include <chrono>
#include <utility>

#include "qnemu/display/DisplayInterface.h"

namespace qnemu
{

EmulationLoop::EmulationLoop(EmulationCore& core,
    std::shared_ptr<DisplayInterface> display) :
    core_(core),
    display_(std::move(display))
{
}

EmulationLoop::~EmulationLoop()
{
    stop();
}

void EmulationLoop::start()
{
    if (!running_.exchange(true)) {
        work_ = std::thread(&EmulationLoop::run, this);
    }
}

void EmulationLoop::stop()
{
    running_.store(false);
    pauseCondition_.notify_all();
    if (work_.joinable()) {
        work_.join();
    }
}

void EmulationLoop::setPaused(bool paused)
{
    if (paused_.exchange(paused) == paused) {
        return;
    }
    if (!paused) {
        pauseCondition_.notify_all();
    }
}

void EmulationLoop::run()
{
    using Clock = std::chrono::steady_clock;
    const double rate = core_.frameRate() > 0.0 ? core_.frameRate() : 60.0;
    const auto frameInterval = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / rate));

    bool displayEnabled = true;
    uint64_t lastFrameCount = core_.frameCount();
    auto nextFrame = Clock::now();

    while (running_.load()) {
        if (paused_.load()) {
            std::unique_lock lock(pauseMutex_);
            pauseCondition_.wait(lock, [this] {
                return !paused_.load() || !running_.load();
            });
        }
        if (!running_.load()) {
            break;
        }

        core_.step();

        const bool stopped = core_.isCpuStopped();
        if (display_) {
            if (stopped && displayEnabled) {
                display_->disable();
                displayEnabled = false;
            } else if (!stopped && !displayEnabled) {
                display_->enable();
                displayEnabled = true;
            }
        }

        const uint64_t frameCount = core_.frameCount();
        if (frameCount != lastFrameCount) {
            lastFrameCount = frameCount;
            nextFrame += frameInterval;
            const auto now = Clock::now();
            if (nextFrame < now) {
                // Do not accumulate a large debt after a slow frame.
                nextFrame = now;
            } else {
                std::this_thread::sleep_until(nextFrame);
            }
        }
    }
}

}  // namespace qnemu
