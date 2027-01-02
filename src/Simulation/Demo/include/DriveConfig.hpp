#pragma once

#include <chrono>
#include <cstdint>

namespace HitchHike::Simulation::Demo
{
    inline constexpr char TwistTopic[] = "cmd_vel";
    inline constexpr unsigned SerialBus = 1;
    inline constexpr std::uint8_t ModbusUnit = 1;
    inline constexpr double WheelDiameter_m = 0.2;
    inline constexpr double TrackWidth_m = 0.4;
    inline constexpr auto CommandTimeout = std::chrono::milliseconds(500);
}
