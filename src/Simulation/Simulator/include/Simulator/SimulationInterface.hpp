#pragma once

#include <Entities/EntitySpec.hpp>
#include <diagnostics/Status.hpp>
#include <concepts>
#include <cstdint>

namespace HitchHike::Simulation
{
    template<typename T>
    concept IsSimulator = requires(T& simulator, const EntitySpec& entity, EntityID& id, double duration_s)
    {
        { simulator.Spawn(entity, id) } -> std::same_as<Diagnostics::STATUS>;
        { simulator.Step(duration_s) } -> std::same_as<Diagnostics::STATUS>;
        { simulator.GetEntityHandle(id) } -> std::same_as<EntityHandleResult>;
        { simulator.EraseEntity(id) } -> std::same_as<Diagnostics::STATUS>;
    };

    class SimulationInterface
    {
    public:
        virtual ~SimulationInterface() = default;
        // Writes the opaque, world-local ID only on success. Single-threaded API.
        virtual Diagnostics::STATUS Spawn(const EntitySpec& entity, EntityID& id) = 0;
        virtual Diagnostics::STATUS Step(double duration_s) = 0;
        // A borrowed handle is valid until its entity is erased or the world is destroyed.
        virtual EntityHandleResult GetEntityHandle(EntityID id) = 0;
        // Returns DATA_INVALID for an unknown ID. IDs are not reused within a world.
        virtual Diagnostics::STATUS EraseEntity(EntityID id) = 0;
    };
}
