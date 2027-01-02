#include <Simulator/Native2D.hpp>
#include <zlac8015d/ModbusResponder.hpp>
#include <zlac8015d/SimulatedDrive.hpp>
#include <motor_interfaces/srv/exchange_rtu.hpp>
#include <communication/Communicator.hpp>
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>

int main(int argc, char** argv)
{
    using namespace HitchHike;
    using namespace HitchHike::Simulation;
    using namespace HitchHike::Communication;
    using ExchangeRtu = motor_interfaces::srv::ExchangeRtu;
    using namespace std::chrono_literals;
    constexpr std::uint8_t unit = 1;
    constexpr unsigned encoderCountsPerRevolution = 1024;
    constexpr auto tick = 10ms;

    Native2D world;
    EntityID id{};
    if (world.Spawn(DifferentialDriveSpec{0.2, 0.4}, id) != Diagnostics::OK)
    {
        std::cerr << "Could not spawn the demo robot\n";
        return 1;
    }
    const EntityHandleResult handle = world.GetEntityHandle(id);
    DifferentialDriveHandle& robot = std::get<std::reference_wrapper<DifferentialDriveHandle>>(*handle).get();
    ZLAC8015DEmulator device(encoderCountsPerRevolution);
    SimulatedDrive binding(device, robot);

    // The Communicator executor and the simulation loop share device state.
    std::mutex simulationMutex;
    Communicator comm;
    if (comm.InstallCommunicatorApp<RosCommunicatorApp>("ros") != Diagnostics::OK)
    {
        return 1;
    }
    RosCommunicatorApp* app = comm.GetCommunicatorApp<RosCommunicatorApp>("ros");
    if (!app || app->Setup(argc, argv) != Diagnostics::OK ||
        app->Login("native2d_simulator") != Diagnostics::OK ||
        app->CreateService<ExchangeRtu>("exchange_rtu", [&](const ExchangeRtu::Request& request)
        {
            const std::lock_guard<std::mutex> lock(simulationMutex);
            const HAL::Frame reply = RespondToRequest(device, unit, request.request_frame, binding.Measurements());
            ExchangeRtu::Response response;
            response.response_frame.assign(reply.begin(), reply.end());
            return response;
        }) != Diagnostics::OK)
    {
        std::cerr << "Could not start the simulated RTU service\n";
        return 1;
    }
    using Clock = std::chrono::steady_clock;
    std::cout << "Ready: serving simulated Modbus RTU unit " << static_cast<unsigned>(unit) << std::endl;
    Clock::time_point nextTick = Clock::now() + tick;
    Clock::time_point nextReport = Clock::now() + 1s;
    while (comm.IsRunning())
    {
        std::this_thread::sleep_until(nextTick);
        RobotSnapshot pose;
        {
            const std::lock_guard<std::mutex> lock(simulationMutex);
            binding.ApplyCommands();
            world.Step(std::chrono::duration<double>(tick).count());
            pose = robot.Snapshot();
        }
        const Clock::time_point now = Clock::now();
        if (now >= nextReport)
        {
            std::cout << "Pose: x=" << pose.x_m << " m, y=" << pose.y_m
                      << " m, heading=" << pose.heading_rad << " rad" << std::endl;
            nextReport = now + 1s;
        }
        nextTick += tick;
        if (nextTick <= now)
        {
            nextTick = now + tick;
        }
    }
}
