#include <zlac8015d/ZLAC8015DEmulator.hpp>
#include <gtest/gtest.h>
#include <numbers>
#include <stdexcept>

namespace
{
using Device = HitchHike::Simulation::ZLAC8015DEmulator;
using Result = Device::Result;

class VelocityDevice : public testing::Test
{
protected:
    Device device{1024};
    Result Write(unsigned address, std::initializer_list<std::uint16_t> words)
    {
        return device.Write(address, words);
    }
};

TEST_F(VelocityDevice, EnableStopAndReset)
{
    EXPECT_EQ(Write(0x200E, {8}), Result::InvalidState);
    EXPECT_EQ(Write(0x200D, {4}), Result::UnsupportedMode);
    ASSERT_EQ(Write(0x200D, {3, 8}), Result::Ok);
    for (auto targets : {std::array<unsigned short, 2>{100, 100}, {0xff9c, 0xff9c}, {100, 0xff9c}})
    {
        ASSERT_EQ(device.Write(0x2088, targets), Result::Ok);
        EXPECT_EQ(device.Commands()[0].targetRpm, static_cast<std::int16_t>(targets[0]));
        EXPECT_EQ(device.Commands()[1].targetRpm, static_cast<std::int16_t>(targets[1]));
    }
    EXPECT_EQ(Write(0x2031, {7}), Result::UnknownRegister);
    ASSERT_EQ(Write(0x200E, {5}), Result::Ok);
    EXPECT_EQ(device.State(), Device::DriveState::QuickStopped);
    EXPECT_EQ(device.Commands()[0].targetRpm, 0);
    EXPECT_EQ(device.Commands()[1].targetRpm, 0);
    EXPECT_EQ(Write(0x2088, {1}), Result::InvalidState);
    ASSERT_EQ(Write(0x200E, {8}), Result::Ok);
    ASSERT_EQ(Write(0x200E, {7}), Result::Ok);
    EXPECT_EQ(device.State(), Device::DriveState::Stopped);
    device.Reset();
    EXPECT_EQ(Write(0x200E, {8}), Result::InvalidState);
}

TEST_F(VelocityDevice, RampSettingsAndPairedWrites)
{
    std::array<std::uint16_t, 6> ramps{};
    ASSERT_EQ(Write(0x2080, {0, 32767, 3, 4, 5, 6}), Result::Ok);
    EXPECT_EQ(Write(0x2080, {2, 32768}), Result::InvalidValue);
    ASSERT_EQ(device.Read(0x2080, ramps, {}), Result::Ok);
    EXPECT_EQ(ramps, (decltype(ramps){0, 32767, 3, 4, 5, 6}));
    ASSERT_EQ(Write(0x200D, {3, 8}), Result::Ok);
    ASSERT_EQ(Write(0x2089, {250}), Result::Ok);
    EXPECT_EQ(Write(0x2088, {100, 3001}), Result::InvalidValue);
    EXPECT_EQ(device.Commands()[0].targetRpm, 0);
    EXPECT_EQ(device.Commands()[1].targetRpm, 250);
    device.Reset();
    ASSERT_EQ(device.Read(0x2080, ramps, {}), Result::Ok);
    EXPECT_EQ(ramps, (decltype(ramps){500, 500, 500, 500, 10, 10}));
}

TEST_F(VelocityDevice, FeedbackUsesMeasuredMotion)
{
    constexpr double turn = 2 * std::numbers::pi;
    ASSERT_EQ(Write(0x200D, {3, 8}), Result::Ok);
    ASSERT_EQ(Write(0x2088, {0xff9c, 100}), Result::Ok);
    std::array<Device::Measurement, 2> wheels{{{-50 * turn / 60, -turn}, {turn, 65 * turn}}};
    std::array<std::uint16_t, 6> words{};
    ASSERT_EQ(device.Read(0x20A7, words, wheels), Result::Ok);
    EXPECT_EQ(words, (decltype(words){0xffff, 0xfc00, 1, 1024, 0xfe0c, 600}));
    EXPECT_EQ(Write(0x20A7, {1}), Result::ReadOnly);
    wheels[1].positionRad = 1e20;
    auto previous = words;
    EXPECT_EQ(device.Read(0x20A7, words, wheels), Result::InvalidValue);
    EXPECT_EQ(words, previous);
}
}
