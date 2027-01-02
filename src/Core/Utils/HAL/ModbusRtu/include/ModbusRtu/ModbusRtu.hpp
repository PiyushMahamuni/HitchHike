#pragma once

#include <ModbusRtu/ModbusInterface.hpp>

namespace HitchHike::HAL
{
    namespace ModbusFunction
    {
        inline constexpr std::uint8_t WriteSingleRegister = 0x06;
        inline constexpr std::uint8_t ReadHoldingRegisters = 0x03;
        inline constexpr std::uint8_t WriteMultipleRegisters = 0x10;
        inline constexpr std::uint8_t ExceptionMask = 0x80;
    }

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

        struct Result
        {
            Status status;
            std::uint8_t exceptionCode = 0;
        };

        explicit ModbusRtuClient(ModbusInterface interface);
        Result WriteSingle(std::uint8_t unit, std::uint16_t address, std::uint16_t value) const;
        Result WriteMultiple(std::uint8_t unit, std::uint16_t address, std::span<const std::uint16_t> words) const;
        Result ReadHolding(std::uint8_t unit, std::uint16_t address, std::span<std::uint16_t> words) const;

    private:
        ModbusInterface interface;
    };
}
