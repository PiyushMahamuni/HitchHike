#pragma once

#include <Entities/EntitySpec.hpp>
#include <zlac8015d/ZLAC8015DEmulator.hpp>
#include <numbers>

namespace HitchHike::Simulation
{
    // The world owner calls ApplyCommands on each binding before stepping the world once.
    class SimulatedDrive
    {
    public:
        SimulatedDrive(ZLAC8015DEmulator& device, DifferentialDriveHandle& robot)
            : device(device), robot(robot) {}

        void ApplyCommands()
        {
            constexpr double rpmToRadPerSec = 2 * std::numbers::pi / 60;
            const std::array<ZLAC8015DEmulator::Command, 2>& commands = device.Commands();
            robot.SetWheelVelocities({commands[0].targetRpm * rpmToRadPerSec,
                                      commands[1].targetRpm * rpmToRadPerSec});
        }

        std::array<ZLAC8015DEmulator::Measurement, 2> Measurements() const
        {
            const RobotSnapshot snapshot = robot.Snapshot();
            return {{{snapshot.wheelVelocity_radps[0], snapshot.wheelPosition_rad[0]},
                     {snapshot.wheelVelocity_radps[1], snapshot.wheelPosition_rad[1]}}};
        }

    private:
        ZLAC8015DEmulator& device;
        DifferentialDriveHandle& robot;
    };
}
