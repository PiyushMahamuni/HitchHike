#pragma once

#include <Simulator/Native2D.hpp>
#include <memory>
#include <variant>

namespace HitchHike::Simulation
{
    enum class BackendKind { Native2D };

    using Simulator_VT = std::variant<std::unique_ptr<Native2D>>;

    Simulator_VT CreateSimulation(BackendKind backend);
}
