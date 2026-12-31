#include <Simulator/SimulationInterface.hpp>
#include <Entities/DifferentialDriveRobot.hpp>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace HitchHike::Simulation
{
    namespace
    {
        class Native2D final : public SimulationInterface
        {
        public:
            DifferentialDriveHandle& Spawn(const EntitySpec& entity) override
            {
                robots.push_back(std::make_unique<DifferentialDriveRobot>(std::get<DifferentialDriveSpec>(entity)));
                return *robots.back();
            }

            void Step(double duration_s) override
            {
                if (!std::isfinite(duration_s) || duration_s < 0)
                {
                    throw std::invalid_argument("Step duration must be finite and nonnegative");
                }
                if (duration_s > 0)
                {
                    for (const std::unique_ptr<DifferentialDriveRobot>& robot : robots)
                    {
                        robot->Advance(duration_s);
                    }
                }
            }

        private:
            std::vector<std::unique_ptr<DifferentialDriveRobot>> robots;
        };
    }

    std::unique_ptr<SimulationInterface> CreateSimulation(BackendKind backend)
    {
        if (backend != BackendKind::Native2D)
        {
            throw std::invalid_argument("Unsupported simulation backend");
        }
        return std::make_unique<Native2D>();
    }
}
