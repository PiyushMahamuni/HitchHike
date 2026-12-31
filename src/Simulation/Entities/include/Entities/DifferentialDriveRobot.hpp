#pragma once

#include <Entities/EntitySpec.hpp>

namespace HitchHike::Simulation
{
    class DifferentialDriveRobot final : public DifferentialDriveHandle
    {
    public:
        explicit DifferentialDriveRobot(DifferentialDriveSpec spec);
        void SetWheelVelocities(std::array<double, 2> targets_radps) override;
        RobotSnapshot Snapshot() const override { return measured; }
        // Called by the world with a positive, finite timestep.
        void Advance(double duration_s);

    private:
        DifferentialDriveSpec geometry;
        std::array<double, 2> targets{};
        RobotSnapshot measured{};
    };
}
