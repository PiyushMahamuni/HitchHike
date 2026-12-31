#pragma once

#include <Simulator/SimulationInterface.hpp>
#include <Entities/DifferentialDriveRobot.hpp>
#include <memory>
#include <map>

namespace HitchHike::Simulation
{
    class Native2D final : public SimulationInterface
    {
    public:
        Diagnostics::STATUS Spawn(const EntitySpec& entity, EntityID& id) override;
        Diagnostics::STATUS Step(double duration_s) override;
        EntityHandleResult GetEntityHandle(EntityID id) override;
        Diagnostics::STATUS EraseEntity(EntityID id) override;

    private:
        std::map<EntityID, std::unique_ptr<DifferentialDriveRobot>> entities;
        EntityID nextId{};
    };

    static_assert(IsSimulator<Native2D>);
}
