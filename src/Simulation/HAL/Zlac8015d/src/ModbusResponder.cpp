#include <zlac8015d/ModbusResponder.hpp>

namespace HitchHike::Simulation
{
    HAL::Frame RespondToRequest(ZLAC8015DEmulator& device, std::uint8_t unit,
                                std::span<const std::uint8_t> request,
                                const std::array<ZLAC8015DEmulator::Measurement, 2>& measured)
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
        else if (request[1] == HAL::ModbusFunction::ReadHoldingRegisters ||
                 request[1] == HAL::ModbusFunction::WriteMultipleRegisters)
        {
            error = 3;
            if (request.size() >= 8)
            {
                const unsigned count = (request[4] << 8) | request[5];
                const std::uint16_t address = (request[2] << 8) | request[3];
                ZLAC8015DEmulator::Result result = ZLAC8015DEmulator::Result::InvalidValue;
                HAL::Frame response{unit, request[1]};
                if (request[1] == HAL::ModbusFunction::ReadHoldingRegisters &&
                    request.size() == 8 && count > 0 && count <= 125)
                {
                    std::vector<std::uint16_t> words(count);
                    result = device.Read(address, words, measured);
                    response.push_back(static_cast<std::uint8_t>(2 * count));
                    for (std::uint16_t word : words)
                    {
                        response.push_back(static_cast<std::uint8_t>(word >> 8));
                        response.push_back(static_cast<std::uint8_t>(word));
                    }
                }
                else if (request[1] == HAL::ModbusFunction::WriteMultipleRegisters &&
                         count > 0 && count <= 123 && request.size() == 9 + 2 * count &&
                         request[6] == 2 * count)
                {
                    std::vector<std::uint16_t> words(count);
                    for (unsigned i = 0; i < count; ++i)
                    {
                        words[i] = (request[7 + 2*i] << 8) | request[8 + 2*i];
                    }
                    result = device.Write(address, words);
                    response.assign(request.begin(), request.begin() + 6);
                }
                if (result == ZLAC8015DEmulator::Result::Ok)
                {
                    HAL::AppendCrc(response);
                    return response;
                }
                if (result == ZLAC8015DEmulator::Result::UnknownRegister || result == ZLAC8015DEmulator::Result::ReadOnly)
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
