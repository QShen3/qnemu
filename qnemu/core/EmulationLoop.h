/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include "qnemu/core/EmulationCore.h"

namespace qnemu
{

class DisplayInterface;

/**
 * Host-side emulation thread shared by console cores.
 *
 * Owns run/pause state, frame pacing (driven by EmulationCore::frameRate())
 * and display blanking while the CPU is stopped.  It is Qt-free so headless
 * tests and the ROM runner can use it without the GUI stack.
 */
class EmulationLoop
{
public:
    EmulationLoop(EmulationCore& core, std::shared_ptr<DisplayInterface> display);
    ~EmulationLoop();

    EmulationLoop(const EmulationLoop&) = delete;
    EmulationLoop& operator=(const EmulationLoop&) = delete;

    void start();
    void stop();
    void setPaused(bool paused);
    bool isPaused() const { return paused_.load(); }

private:
    void run();

    EmulationCore& core_;
    std::shared_ptr<DisplayInterface> display_;
    std::thread work_;
    std::atomic_bool running_ {false};
    std::atomic_bool paused_ {false};
    std::mutex pauseMutex_;
    std::condition_variable pauseCondition_;
};

}  // namespace qnemu
