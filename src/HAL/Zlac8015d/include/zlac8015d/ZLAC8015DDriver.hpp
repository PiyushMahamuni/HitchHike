#pragma once

#include <ModbusRtu/ModbusRtu.hpp>
#include <array>

namespace HitchHike::HAL
{
    class ZLAC8015DDriver
    {
    public:
        ZLAC8015DDriver(ModbusRtuClient& client, std::uint8_t unit);
        ModbusRtuClient::Result SelectVelocityMode() const;
        ModbusRtuClient::Result Enable() const;
        ModbusRtuClient::Result Stop() const;
        ModbusRtuClient::Result SetWheelSpeeds(std::int16_t left_rpm, std::int16_t right_rpm) const;
        struct WheelFeedback
        {
            std::int32_t position_counts;
            double velocity_rpm;
        };
        ModbusRtuClient::Result ReadFeedback(std::array<WheelFeedback, 2>& wheels) const;

    private:
        ModbusRtuClient& client;
        std::uint8_t unit;
    };
}
