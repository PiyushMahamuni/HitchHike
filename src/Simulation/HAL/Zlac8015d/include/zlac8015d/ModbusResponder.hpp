#pragma once

#include <ModbusRtu/ModbusRtu.hpp>
#include <zlac8015d/ZLAC8015DEmulator.hpp>

namespace HitchHike::Simulation
{
    // Supply the tick's measurement snapshot when serving feedback reads.
    HAL::Frame RespondToRequest(ZLAC8015DEmulator& device, std::uint8_t unit,
                                std::span<const std::uint8_t> request,
                                const std::array<ZLAC8015DEmulator::Measurement, 2>& measured = {});
}
