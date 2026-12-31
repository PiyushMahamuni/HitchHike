#include <Simulator/Native2D.hpp>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>

namespace HitchHike::Simulation
{
    Diagnostics::STATUS Native2D::Spawn(const EntitySpec& entity, EntityID& id)
    {
        if (nextId == std::numeric_limits<EntityID>::max())
        {
            return Diagnostics::LOW_RESOURCE;
        }

        try
        {
            std::visit([this](const DifferentialDriveSpec& spec)
            {
                entities.emplace(nextId, std::make_unique<DifferentialDriveRobot>(spec));
            }, entity);
        }
        catch (const std::invalid_argument&)
        {
            return Diagnostics::DATA_INVALID;
        }
        catch (const std::bad_alloc&)
        {
            return Diagnostics::LOW_RESOURCE;
        }

        id = nextId++;
        return Diagnostics::OK;
    }

    Diagnostics::STATUS Native2D::Step(double duration_s)
    {
        if (!std::isfinite(duration_s) || duration_s < 0)
        {
            return Diagnostics::DATA_INVALID;
        }
        if (duration_s > 0)
        {
            for (const auto& [id, robot] : entities)
            {
                robot->Advance(duration_s);
            }
        }
        return Diagnostics::OK;
    }

    EntityHandleResult Native2D::GetEntityHandle(EntityID id)
    {
        const decltype(entities)::const_iterator entity = entities.find(id);
        if (entity == entities.end())
        {
            return std::nullopt;
        }
        DifferentialDriveHandle& handle = *entity->second;
        return EntityHandle_VT{std::ref(handle)};
    }

    Diagnostics::STATUS Native2D::EraseEntity(EntityID id)
    {
        return entities.erase(id) ? Diagnostics::OK : Diagnostics::DATA_INVALID;
    }
}
