#include <Entities/DifferentialDriveRobot.hpp>
#include <cmath>
#include <stdexcept>

namespace HitchHike::Simulation
{
    DifferentialDriveRobot::DifferentialDriveRobot(DifferentialDriveSpec spec) : geometry(spec)
    {
        if (!std::isfinite(spec.wheelDiameter_m) || spec.wheelDiameter_m <= 0 ||
            !std::isfinite(spec.trackWidth_m) || spec.trackWidth_m <= 0)
        {
            throw std::invalid_argument("Wheel diameter and track width must be finite and positive");
        }
    }

    void DifferentialDriveRobot::SetWheelVelocities(std::array<double, 2> targets_radps)
    {
        if (!std::isfinite(targets_radps[0]) || !std::isfinite(targets_radps[1]))
        {
            throw std::invalid_argument("Wheel targets must be finite");
        }
        targets = targets_radps;
    }

    void DifferentialDriveRobot::Advance(double duration_s)
    {
        measured.wheelVelocity_radps = targets;
        const double left_rad = targets[0] * duration_s;
        const double right_rad = targets[1] * duration_s;
        measured.wheelPosition_rad[0] += left_rad;
        measured.wheelPosition_rad[1] += right_rad;

        const double radius_m = geometry.wheelDiameter_m / 2;
        const double distance_m = (right_rad + left_rad) * radius_m / 2;
        const double yaw_rad = (right_rad - left_rad) * radius_m / geometry.trackWidth_m;
        // Exact circular arc for constant wheel speeds, including the straight-line limit.
        const double halfYaw_rad = yaw_rad / 2;
        const double chord_m = halfYaw_rad == 0 ? distance_m :
            distance_m * (std::sin(halfYaw_rad) / halfYaw_rad);
        measured.x_m += chord_m * std::cos(measured.heading_rad + halfYaw_rad);
        measured.y_m += chord_m * std::sin(measured.heading_rad + halfYaw_rad);
        measured.heading_rad += yaw_rad;
    }
}
