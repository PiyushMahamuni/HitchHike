#pragma once

#include <simulation_interfaces/msg/robot_snapshot.hpp>

namespace HitchHike::Simulation::Demo
{
    using Telemetry = simulation_interfaces::msg::RobotSnapshot;
    inline constexpr char TelemetryTopic[] = "simulation/robot_snapshot";
}
