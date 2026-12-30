#include <zlac8015d/ModbusResponder.hpp>

namespace HitchHike::Simulation
{
    HAL::Frame RespondToRequest(ZLAC8015DEmulator& device, std::uint8_t unit,
                                std::span<const std::uint8_t> request)
    {
        if (unit == 0
            || unit > 247
            || request.size() > 256
            || !HAL::HasValidCrc(request)
            || request[0] != unit
        )
        {
            return {};
        }

        std::uint8_t error = 1; // Illegal function.
        if (request[1] == HAL::ModbusFunction::WriteSingleRegister)
        {
            error = 3; // Illegal value or malformed function data.
            if (request.size() == 8)
            {
                std::uint16_t address = (request[2] << 8) | request[3];
                std::uint16_t value = (request[4] << 8) | request[5];
                using Result = ZLAC8015DEmulator::Result;
                Result result = device.Write(address, std::span{&value, 1});
                if (result == Result::Ok)
                {
                    return {request.begin(), request.end()};
                }
                if (result == Result::UnknownRegister || result == Result::ReadOnly)
                {
                    error = 2;
                }
            }
        }
        HAL::Frame reply{unit, static_cast<std::uint8_t>(request[1] | HAL::ModbusFunction::ExceptionMask), error};
        HAL::AppendCrc(reply);
        return reply;
    }
}
