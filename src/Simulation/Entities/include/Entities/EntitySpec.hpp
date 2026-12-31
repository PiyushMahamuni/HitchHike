#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <variant>

namespace HitchHike::Simulation
{
    struct DifferentialDriveSpec
    {
        double wheelDiameter_m;
        double trackWidth_m;
    };

    using EntitySpec = std::variant<DifferentialDriveSpec>;
    using EntityID = std::uint64_t;

    struct RobotSnapshot
    {
        // Left first. Positive rotation drives that wheel forward.
        std::array<double, 2> wheelVelocity_radps{};
        std::array<double, 2> wheelPosition_rad{};
        double x_m{};
        double y_m{};
        double heading_rad{};
    };

    class DifferentialDriveHandle
    {
    public:
        virtual void SetWheelVelocities(std::array<double, 2> targets_radps) = 0;
        virtual RobotSnapshot Snapshot() const = 0;
    protected:
        virtual ~DifferentialDriveHandle() = default;
    };

    using EntityHandle_VT = std::variant<std::reference_wrapper<DifferentialDriveHandle>>;
    using EntityHandleResult = std::optional<EntityHandle_VT>;
}
