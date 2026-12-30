#include <ModbusRtu/ModbusRtu.hpp>
#include <stdexcept>
#include <utility>

namespace HitchHike::HAL
{
    namespace
    {
        std::uint16_t Crc(std::span<const std::uint8_t> bytes)
        {
            std::uint16_t crc = 0xffff;
            for (auto byte : bytes)
            {
                crc ^= byte;
                for (int bit = 0; bit < 8; ++bit)
                {
                    crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
                }
            }
            return crc;
        }
    }

    void AppendCrc(Frame& frame)
    {
        std::uint16_t crc = Crc(frame);
        frame.push_back(static_cast<std::uint8_t>(crc));
        frame.push_back(static_cast<std::uint8_t>(crc >> 8));
    }

    bool HasValidCrc(std::span<const std::uint8_t> frame)
    {
        return frame.size() >= 4 && Crc(frame) == 0;
    }

    ModbusRtuClient::ModbusRtuClient(Exchange exchange)
        : exchange(std::move(exchange))
    {
        if (!this->exchange)
        {
            throw std::invalid_argument("Missing RTU transport");
        }
    }

    ModbusRtuClient::Result ModbusRtuClient::WriteSingle(
        std::uint8_t unit, std::uint16_t address, std::uint16_t value) const
    {
        if (unit == 0 || unit > 247)
        {
            throw std::invalid_argument("WriteSingle requires a unicast unit address");
        }

        Frame request{unit, ModbusFunction::WriteSingleRegister, static_cast<std::uint8_t>(address >> 8),
                                    static_cast<std::uint8_t>(address), static_cast<std::uint8_t>(value >> 8),
                                    static_cast<std::uint8_t>(value)};

        AppendCrc(request);
        Frame reply = exchange(request);
        if (reply.empty())
        {
            return {Status::NoReply};
        }
        if (reply == request)
        {
            return {Status::Ok};
        }
        if (reply.size() == 5
                && reply[0] == unit
                && reply[1] == (ModbusFunction::WriteSingleRegister | ModbusFunction::ExceptionMask)
                && reply[2] != 0 && HasValidCrc(reply))
        {
            return {Status::DeviceException, reply[2]};
        }

        return {Status::InvalidReply};
    }
}
