#include <zlac8015d/ZLAC8015DDriver.hpp>

namespace HitchHike::HAL
{
    namespace
    {
        constexpr std::uint16_t ControlWord = 0x200E;
        constexpr std::uint16_t EnableDrive = 8;
        constexpr std::uint16_t StopDrive = 7;
        constexpr std::uint16_t LeftTargetVelocity = 0x2088;
        constexpr std::uint16_t LeftPositionHigh = 0x20A7;
        constexpr double VelocityUnitsPerRpm = 10;
    }

    ModbusRtuClient::Result ZLAC8015DDriver::Enable() const
    {
        return client.WriteSingle(unit, ControlWord, EnableDrive);
    }

    ModbusRtuClient::Result ZLAC8015DDriver::Stop() const
    {
        return client.WriteSingle(unit, ControlWord, StopDrive);
    }

    ModbusRtuClient::Result ZLAC8015DDriver::SetWheelSpeeds(std::int16_t left_rpm, std::int16_t right_rpm) const
    {
        const std::array words{static_cast<std::uint16_t>(left_rpm), static_cast<std::uint16_t>(right_rpm)};
        return client.WriteMultiple(unit, LeftTargetVelocity, words);
    }

    ModbusRtuClient::Result ZLAC8015DDriver::ReadFeedback(std::array<WheelFeedback, 2>& wheels) const
    {
        // Two high/low position pairs followed by the left/right measured velocities.
        std::array<std::uint16_t, 6> words{};
        const ModbusRtuClient::Result result = client.ReadHolding(unit, LeftPositionHigh, words);
        if (result.status == ModbusRtuClient::Status::Ok)
        {
            for (std::size_t i = 0; i < wheels.size(); ++i)
            {
                const std::uint32_t position = (std::uint32_t{words[2*i]} << 16) | words[2*i + 1];
                wheels[i] = {static_cast<std::int32_t>(position),
                             static_cast<std::int16_t>(words[4+i]) / VelocityUnitsPerRpm};
            }
        }
        return result;
    }
    ZLAC8015DDriver::ZLAC8015DDriver(ModbusRtuClient& client, std::uint8_t unit)
        : client(client), unit(unit)
    {
    }

    ModbusRtuClient::Result ZLAC8015DDriver::SelectVelocityMode() const
    {
        return client.WriteSingle(unit, 0x200D, 3);
    }
}
