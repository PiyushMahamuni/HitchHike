#pragma once

#include <Entities/EntitySpec.hpp>
#include <memory>

namespace HitchHike::Simulation
{
    enum class BackendKind { Native2D };

    class SimulationInterface
    {
    public:
        virtual ~SimulationInterface() = default;
        // Borrowed handle remains valid until world destruction. Single-threaded API.
        virtual DifferentialDriveHandle& Spawn(const EntitySpec& entity) = 0;
        virtual void Step(double duration_s) = 0;
    };

    std::unique_ptr<SimulationInterface> CreateSimulation(BackendKind backend);
}
