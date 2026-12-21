/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/core/EmulationCore.h"
#include "qnemu/core/EmulationLoop.h"
#include "qnemu/display/DisplayInterface.h"

namespace qnemuTest
{

namespace
{

class FakeCore : public qnemu::EmulationCore
{
public:
    void step() override
    {
        frames.fetch_add(1, std::memory_order_relaxed);
    }

    bool isCpuStopped() const override { return stopped.load(); }
    uint64_t frameCount() const override { return frames.load(); }
    double frameRate() const override { return 1000.0; }

    std::atomic<uint64_t> frames {0};
    std::atomic_bool stopped {false};
};

class RecordingDisplay : public qnemu::DisplayInterface
{
public:
    void presentFrame(const qnemu::FrameView&) override
    {
        presentCount.fetch_add(1);
    }

    void enable() override
    {
        enabled.store(true);
        enableCount.fetch_add(1);
    }

    void disable() override
    {
        enabled.store(false);
        disableCount.fetch_add(1);
    }

    std::atomic_bool enabled {true};
    std::atomic<int> presentCount {0};
    std::atomic<int> enableCount {0};
    std::atomic<int> disableCount {0};
};

template <typename Predicate>
bool waitUntil(Predicate predicate,
    std::chrono::milliseconds timeout = std::chrono::milliseconds(5000))
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

}  // namespace

TEST(EmulationLoopTest, RunsFramesAndStopsCleanly)
{
    FakeCore core;
    auto display = std::make_shared<RecordingDisplay>();
    qnemu::EmulationLoop loop(core, display);

    loop.start();
    ASSERT_TRUE(waitUntil([&core] { return core.frameCount() >= 5; }));
    loop.stop();

    const uint64_t stoppedAt = core.frameCount();
    ASSERT_GE(stoppedAt, 5U);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    EXPECT_EQ(core.frameCount(), stoppedAt);
}

TEST(EmulationLoopTest, PausesAndResumesWithoutLosingTheCounter)
{
    FakeCore core;
    auto display = std::make_shared<RecordingDisplay>();
    qnemu::EmulationLoop loop(core, display);

    loop.start();
    ASSERT_TRUE(waitUntil([&core] { return core.frameCount() >= 3; }));

    loop.setPaused(true);
    EXPECT_TRUE(loop.isPaused());
    // Let an in-flight step finish, then verify the thread stays parked.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const uint64_t pausedAt = core.frameCount();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    EXPECT_EQ(core.frameCount(), pausedAt);

    loop.setPaused(false);
    EXPECT_FALSE(loop.isPaused());
    ASSERT_TRUE(waitUntil([&core, pausedAt] { return core.frameCount() > pausedAt; }));
    loop.stop();
}

TEST(EmulationLoopTest, BlanksDisplayWhileCpuIsStopped)
{
    FakeCore core;
    auto display = std::make_shared<RecordingDisplay>();
    qnemu::EmulationLoop loop(core, display);

    core.stopped.store(true);
    loop.start();
    ASSERT_TRUE(waitUntil([&display] { return !display->enabled.load(); }));
    EXPECT_GT(display->disableCount.load(), 0);

    core.stopped.store(false);
    ASSERT_TRUE(waitUntil([&display] { return display->enabled.load(); }));
    EXPECT_GT(display->enableCount.load(), 0);
    loop.stop();
}

TEST(EmulationLoopTest, StopWakesAPausedThread)
{
    FakeCore core;
    auto display = std::make_shared<RecordingDisplay>();
    qnemu::EmulationLoop loop(core, display);

    loop.start();
    ASSERT_TRUE(waitUntil([&core] { return core.frameCount() >= 1; }));
    loop.setPaused(true);
    loop.stop();
    EXPECT_TRUE(loop.isPaused());
}

}  // namespace qnemuTest
