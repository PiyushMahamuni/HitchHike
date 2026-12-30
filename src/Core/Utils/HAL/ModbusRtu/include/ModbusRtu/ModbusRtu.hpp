#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace HitchHike::HAL
{
    namespace ModbusFunction
    {
        inline constexpr std::uint8_t WriteSingleRegister = 0x06;
        inline constexpr std::uint8_t ExceptionMask = 0x80;
    }

    using Frame = std::vector<std::uint8_t>;

    void AppendCrc(Frame& frame);
    bool HasValidCrc(std::span<const std::uint8_t> frame);

    class ModbusRtuClient
    {
    public:

        enum class Status
        {
            Ok,
            NoReply,
            InvalidReply,
            DeviceException
        };

        // One complete RTU transaction. The transport serializes shared bus access,
        // delimits the reply, and returns an empty frame on timeout.
        using Exchange = std::function<Frame(std::span<const std::uint8_t>)>;

        struct Result
        {
            Status status;
            std::uint8_t exceptionCode = 0;
        };

        explicit ModbusRtuClient(Exchange exchange);
        Result WriteSingle(std::uint8_t unit, std::uint16_t address, std::uint16_t value) const;

    private:
        Exchange exchange;
    };
}
