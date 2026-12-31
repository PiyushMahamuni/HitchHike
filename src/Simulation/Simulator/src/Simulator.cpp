#include <Simulator/Simulator.hpp>
#include <stdexcept>

namespace HitchHike::Simulation
{
    Simulator_VT CreateSimulation(BackendKind backend)
    {
        if (backend != BackendKind::Native2D)
        {
            throw std::invalid_argument("Unsupported simulation backend");
        }
        return std::make_unique<Native2D>();
    }
}
