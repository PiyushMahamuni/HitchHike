#pragma once

#include <ModbusRtu/ModbusRtu.hpp>

namespace HitchHike::HAL
{
    class ZLAC8015DDriver
    {
    public:
        ZLAC8015DDriver(ModbusRtuClient& client, std::uint8_t unit);
        ModbusRtuClient::Result SelectVelocityMode() const;

    private:
        ModbusRtuClient& client;
        std::uint8_t unit;
    };
}
