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

    namespace
    {
        void AppendWord(Frame& frame, std::uint16_t value)
        {
            frame.push_back(static_cast<std::uint8_t>(value >> 8));
            frame.push_back(static_cast<std::uint8_t>(value));
        }

        Frame RangeRequest(std::uint8_t unit, std::uint8_t function, std::uint16_t address,
                           std::size_t count, std::size_t limit)
        {
            if (unit == 0 || unit > 247 || count == 0 || count > limit || count > 65536u - address)
            {
                throw std::invalid_argument("Invalid Modbus unit or register range");
            }
            Frame request{unit, function};
            AppendWord(request, address);
            AppendWord(request, static_cast<std::uint16_t>(count));
            return request;
        }

        ModbusRtuClient::Result ValidateResponse(const Frame& reply, const Frame& request)
        {
            using Status = ModbusRtuClient::Status;
            if (reply.empty())
            {
                return {Status::NoReply};
            }
            if (!HasValidCrc(reply) || reply[0] != request[0])
            {
                return {Status::InvalidReply};
            }
            if (reply.size() == 5 && reply[1] == (request[1] | ModbusFunction::ExceptionMask) && reply[2] != 0)
            {
                return {Status::DeviceException, reply[2]};
            }
            return {reply[1] == request[1] ? Status::Ok : Status::InvalidReply};
        }
    }

    ModbusRtuClient::Result ModbusRtuClient::ReadHolding(std::uint8_t unit, std::uint16_t address,
                                                         std::span<std::uint16_t> words) const
    {
        Frame request = RangeRequest(unit, ModbusFunction::ReadHoldingRegisters, address, words.size(), 125);
        AppendCrc(request);
        const Frame reply = exchange(request);
        const Result result = ValidateResponse(reply, request);
        if (result.status != Status::Ok)
        {
            return result;
        }
        if (reply.size() != 5 + words.size_bytes() || reply[2] != words.size_bytes())
        {
            return {Status::InvalidReply};
        }
        for (std::size_t i = 0; i < words.size(); ++i)
        {
            words[i] = (reply[3 + 2*i] << 8) | reply[4 + 2*i];
        }
        return result;
    }

    ModbusRtuClient::Result ModbusRtuClient::WriteMultiple(std::uint8_t unit, std::uint16_t address,
                                                           std::span<const std::uint16_t> words) const
    {
        Frame request = RangeRequest(unit, ModbusFunction::WriteMultipleRegisters, address, words.size(), 123);
        Frame expected = request;
        AppendCrc(expected);
        request.push_back(static_cast<std::uint8_t>(words.size_bytes()));
        for (std::uint16_t word : words)
        {
            AppendWord(request, word);
        }
        AppendCrc(request);
        const Frame reply = exchange(request);
        const Result result = ValidateResponse(reply, request);
        if (result.status == Status::Ok && reply != expected)
        {
            return {Status::InvalidReply};
        }
        return result;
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
