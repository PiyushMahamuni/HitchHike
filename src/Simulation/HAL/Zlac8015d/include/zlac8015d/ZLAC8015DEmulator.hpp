#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace HitchHike::Simulation
{
class ZLAC8015DEmulator
{
public:
    enum class Result
    {
        Ok,
        UnknownRegister,
        ReadOnly,
        InvalidValue,
        UnsupportedMode,
        InvalidState
    };

    enum class DriveState
    {
        Stopped,
        Enabled,
        QuickStopped
    };

    struct Command
    {
        int targetRpm = 0;
        unsigned accelerationMs = 500;
        unsigned decelerationMs = 500;
        unsigned quickStopMs = 10;
    };

    struct Measurement
    {
        double velocityRadPerSec = 0;
        double positionRad = 0;
    };

    // One simulated controller, left channel first. Caller serializes access.
    explicit ZLAC8015DEmulator(unsigned countsPerRevolution);
    void Reset();
    Result Write(std::uint16_t address, std::span<const std::uint16_t> words);
    Result Read(std::uint16_t address, std::span<std::uint16_t> words,
                            const std::array<Measurement, 2>& measured) const;
    const std::array<Command, 2>& Commands() const { return commands; }
    DriveState State() const { return state; }

private:
    Result WriteOne(unsigned address, std::uint16_t word);
    Result ReadOne(unsigned address, std::uint16_t& word,
                   const std::array<Measurement, 2>& measured) const;
    unsigned countsPerRevolution;
    std::array<Command, 2> commands{};
    DriveState state = DriveState::Stopped;
    std::uint16_t mode = 0;
    std::uint16_t control = 0;
};
}
