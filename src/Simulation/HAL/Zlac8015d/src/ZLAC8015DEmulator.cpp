#include <zlac8015d/ZLAC8015DEmulator.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace HitchHike::Simulation
{
    namespace Register
    {
        constexpr std::uint32_t AddressCount = 0xFFFFu + 1u;

        constexpr std::uint16_t ControlMode = 0x200D;
        constexpr std::uint16_t ControlWord = 0x200E;
        constexpr std::uint16_t LeftAccelerationTime = 0x2080;
        constexpr std::uint16_t RightAccelerationTime = 0x2081;
        constexpr std::uint16_t LeftDecelerationTime = 0x2082;
        constexpr std::uint16_t RightDecelerationTime = 0x2083;
        constexpr std::uint16_t LeftQuickStopTime = 0x2084;
        constexpr std::uint16_t RightQuickStopTime = 0x2085;
        constexpr std::uint16_t LeftTargetVelocity = 0x2088;
        constexpr std::uint16_t RightTargetVelocity = 0x2089;
        constexpr std::uint16_t LeftPositionHigh = 0x20A7;
        constexpr std::uint16_t LeftPositionLow = 0x20A8;
        constexpr std::uint16_t RightPositionHigh = 0x20A9;
        constexpr std::uint16_t RightPositionLow = 0x20AA;
        constexpr std::uint16_t LeftActualVelocity = 0x20AB;
        constexpr std::uint16_t RightActualVelocity = 0x20AC;
    }

    namespace
    {
        namespace Mode
        {
            constexpr std::uint16_t Velocity = 3;
            constexpr std::uint16_t HighestDefined = 4; // Torque mode.
        }

        namespace Control
        {
            constexpr std::uint16_t QuickStop = 5;
            constexpr std::uint16_t ClearFault = 6;
            constexpr std::uint16_t Stop = 7;
            constexpr std::uint16_t Enable = 8;
        }

        constexpr unsigned MaxRampTime_ms = 32767;
        constexpr int MaxTargetSpeed_rpm = 3000;
        constexpr int StoppedSpeed_rpm = 0;
        constexpr double RadiansPerRevolution = 2 * std::numbers::pi;
        constexpr double SecondsPerMinute = 60;
        constexpr double VelocityRegisterUnitsPerRpm = 10;
        constexpr unsigned WordsPerPosition = 2;
        constexpr unsigned BitsPerWord = std::numeric_limits<std::uint16_t>::digits;
        // The device specifies a symmetric range, excluding INT32_MIN.
        constexpr std::int32_t MaxEncoderCount = std::numeric_limits<std::int32_t>::max();
    }

    using Result = ZLAC8015DEmulator::Result;

    ZLAC8015DEmulator::ZLAC8015DEmulator(unsigned countsPerRevolution)
        : countsPerRevolution(countsPerRevolution)
    {
        if (!countsPerRevolution)
        {
            throw std::invalid_argument("Encoder counts per revolution must be positive");
        }
    }

    void ZLAC8015DEmulator::Reset()
    {
        *this = ZLAC8015DEmulator(countsPerRevolution);
    }

    Result ZLAC8015DEmulator::Write(std::uint16_t address, std::span<const std::uint16_t> words)
    {
        if (words.empty() || words.size() > Register::AddressCount - address)
        {
            return Result::InvalidValue;
        }
        auto next = *this;
        unsigned index = address;
        for (auto word : words)
        {
            auto result = next.WriteOne(index++, word);
            if (result != Result::Ok)
            {
                return result;
            }
        }
        *this = next;
        return Result::Ok;
    }

    Result ZLAC8015DEmulator::WriteOne(unsigned address, std::uint16_t word)
    {
        if (address == Register::ControlMode)
        {
            if (word != Mode::Velocity)
            {
                return word <= Mode::HighestDefined ? Result::UnsupportedMode : Result::InvalidValue;
            }
            mode = word;
        }
        else if (address == Register::ControlWord)
        {
            switch (word)
            {
                case Control::QuickStop:
                case Control::Stop:
                    state = word == Control::QuickStop ? DriveState::QuickStopped : DriveState::Stopped;
                    for (auto& command : commands)
                    {
                        command.targetRpm = StoppedSpeed_rpm;
                    }
                    break;
                case Control::ClearFault: break; // No modeled faults; do not change drive state.
                case Control::Enable:
                    if (mode != Mode::Velocity)
                    {
                        return Result::InvalidState;
                    }
                    state = DriveState::Enabled;
                    break;
                default: return Result::InvalidValue;
            }
            control = word;
        }
        else if (address >= Register::LeftAccelerationTime && address <= Register::RightQuickStopTime)
        {
            if (word > MaxRampTime_ms)
            {
                return Result::InvalidValue;
            }
            auto& command = commands[address % commands.size()];
            if (address <= Register::RightAccelerationTime)
            {
                command.accelerationMs = word;
            }
            else if (address <= Register::RightDecelerationTime)
            {
                command.decelerationMs = word;
            }
            else
            {
                command.quickStopMs = word;
            }
        }
        else if (address == Register::LeftTargetVelocity || address == Register::RightTargetVelocity)
        {
            int rpm = static_cast<std::int16_t>(word);
            if (std::abs(rpm) > MaxTargetSpeed_rpm)
            {
                return Result::InvalidValue;
            }
            if (state != DriveState::Enabled)
            {
                return Result::InvalidState;
            }
            commands[address - Register::LeftTargetVelocity].targetRpm = rpm;
        }
        else if (address >= Register::LeftPositionHigh && address <= Register::RightActualVelocity)
        {
            return Result::ReadOnly;
        }
        else
        {
            return Result::UnknownRegister;
        }
        return Result::Ok;
    }

    Result ZLAC8015DEmulator::Read(std::uint16_t address, std::span<std::uint16_t> words,
                                   const std::array<Measurement, 2>& measured) const
    {
        if (words.empty() || words.size() > Register::AddressCount - address)
        {
            return Result::InvalidValue;
        }
        std::vector<std::uint16_t> response;
        unsigned index = address;
        for (std::size_t i = 0; i < words.size(); ++i)
        {
            std::uint16_t word{};
            auto result = ReadOne(index++, word, measured);
            if (result != Result::Ok)
            {
                return result;
            }
            response.push_back(word);
        }
        std::copy(response.begin(), response.end(), words.begin());
        return Result::Ok;
    }

    Result ZLAC8015DEmulator::ReadOne(unsigned address, std::uint16_t& word,
                                      const std::array<Measurement, 2>& measured) const
    {
        const auto& command = commands[address % commands.size()];
        switch (address)
        {
            case Register::ControlMode:             word = mode; break;
            case Register::ControlWord:             word = control; break;
            case Register::LeftAccelerationTime:    [[fallthrough]];
            case Register::RightAccelerationTime:   word = command.accelerationMs; break;
            case Register::LeftDecelerationTime:    [[fallthrough]];
            case Register::RightDecelerationTime:   word = command.decelerationMs; break;
            case Register::LeftQuickStopTime:       [[fallthrough]];
            case Register::RightQuickStopTime:      word = command.quickStopMs; break;
            case Register::LeftTargetVelocity:      [[fallthrough]];
            case Register::RightTargetVelocity:     word = command.targetRpm; break;
            case Register::LeftActualVelocity:      [[fallthrough]];
            case Register::RightActualVelocity:
            {
                const double revolutionsPerSecond =
                    measured[address - Register::LeftActualVelocity].velocityRadPerSec / RadiansPerRevolution;
                const double speed = std::round(revolutionsPerSecond * (SecondsPerMinute * VelocityRegisterUnitsPerRpm));

                if (!(speed >= std::numeric_limits<std::int16_t>::min() && speed <= std::numeric_limits<std::int16_t>::max()))
                {
                    return Result::InvalidValue;
                }

                word = static_cast<std::int16_t>(speed);
                break;
            }
            case Register::LeftPositionHigh:        [[fallthrough]];
            case Register::LeftPositionLow:         [[fallthrough]];
            case Register::RightPositionHigh:       [[fallthrough]];
            case Register::RightPositionLow:
            {
                unsigned offset = address - Register::LeftPositionHigh;
                double counts = std::round(measured[offset / WordsPerPosition].positionRad / RadiansPerRevolution * countsPerRevolution);

                if (!(counts >= -MaxEncoderCount && counts <= MaxEncoderCount))
                {
                    return Result::InvalidValue;
                }

                std::uint32_t bits = static_cast<std::uint32_t>(static_cast<std::int32_t>(counts));
                word = static_cast<std::uint16_t>(address == Register::LeftPositionLow || address == Register::RightPositionLow
                    ? bits : bits >> BitsPerWord);
                break;
            }
            default: return Result::UnknownRegister;
        }
        return Result::Ok;
    }
}
