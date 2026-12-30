#include <zlac8015d/ZLAC8015DDriver.hpp>

namespace HitchHike::HAL
{
    ZLAC8015DDriver::ZLAC8015DDriver(ModbusRtuClient& client, std::uint8_t unit)
        : client(client), unit(unit)
    {
    }

    ModbusRtuClient::Result ZLAC8015DDriver::SelectVelocityMode() const
    {
        return client.WriteSingle(unit, 0x200D, 3);
    }
}
