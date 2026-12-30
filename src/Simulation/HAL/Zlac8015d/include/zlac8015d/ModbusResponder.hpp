#pragma once

#include <ModbusRtu/ModbusRtu.hpp>
#include <zlac8015d/ZLAC8015DEmulator.hpp>

namespace HitchHike::Simulation
{
    // Unicast responder for the first driver transaction (function 06).
    HAL::Frame RespondToRequest(ZLAC8015DEmulator& device, std::uint8_t unit,
                                std::span<const std::uint8_t> request);
}
