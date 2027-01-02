#include "DriveConfig.hpp"
#include "Telemetry.hpp"
#include <Simulator/Native2D.hpp>
#include <zlac8015d/ModbusResponder.hpp>
#include <zlac8015d/SimulatedDrive.hpp>
#include <communication/Communicator.hpp>
#include <chrono>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>

int main(int argc, char** argv)
{
    using namespace HitchHike;
    using namespace HitchHike::Simulation;
    using namespace HitchHike::Communication;
    using namespace HitchHike::Simulation::Demo;
    using namespace std::chrono_literals;
    constexpr unsigned encoderCountsPerRevolution = 1024;
    constexpr std::chrono::milliseconds tick = 10ms;
    constexpr std::chrono::milliseconds telemetryPeriod = 50ms;
    constexpr std::chrono::seconds reportPeriod = 1s;
    constexpr double tick_s = std::chrono::duration<double>(tick).count();

    Native2D world;
    EntityID id{};
    if (world.Spawn(DifferentialDriveSpec{WheelDiameter_m, TrackWidth_m}, id) != Diagnostics::OK)
    {
        std::cerr << "Could not spawn the demo robot\n";
        return 1;
    }
    const EntityHandleResult handle = world.GetEntityHandle(id);
    if (!handle)
    {
        std::cerr << "Could not get the demo robot handle\n";
        return 1;
    }
    DifferentialDriveHandle& robot = std::get<std::reference_wrapper<DifferentialDriveHandle>>(*handle).get();
    ZLAC8015DEmulator device(encoderCountsPerRevolution);
    SimulatedDrive binding(device, robot);

    // The Communicator executor and the simulation loop share device state.
    std::mutex simulationMutex;
    Communicator comm;
    try
    {
        HAL::ModbusInterfaceRosSimulation::Serve(comm, argc, argv, SerialBus, [&](std::span<const std::uint8_t> frame)
        {
            const std::lock_guard<std::mutex> lock(simulationMutex);
            return RespondToRequest(device, ModbusUnit, frame, binding.Measurements());
        });
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    using Clock = std::chrono::steady_clock;
    // Reuse the app already installed by the simulated Modbus bridge.
    RosCommunicatorApp* app =
        comm.GetCommunicatorApp<RosCommunicatorApp>(HAL::ModbusInterfaceRosSimulation::BridgeAppName);
    if (!app || app->CreatePublisher<Telemetry>(TelemetryTopic) != Diagnostics::OK)
    {
        std::cerr << "Could not create the simulator telemetry publisher\n";
        return 1;
    }
    const std::shared_ptr<RosPublisher<Telemetry>> publisher = app->GetPublisher<Telemetry>(TelemetryTopic);
    if (!publisher)
    {
        std::cerr << "Could not get the simulator telemetry publisher\n";
        return 1;
    }
    std::cout << "Ready: serving simulated Modbus RTU unit " << static_cast<unsigned>(ModbusUnit) << std::endl;
    const Clock::time_point started = Clock::now();
    Clock::time_point nextTick = started + tick;
    Clock::time_point nextReport = started + reportPeriod;
    Clock::time_point nextPublish = started;
    while (comm.IsRunning())
    {
        std::this_thread::sleep_until(nextTick);
        RobotSnapshot pose;
        {
            const std::lock_guard<std::mutex> lock(simulationMutex);
            binding.ApplyCommands();
            if (world.Step(tick_s) != Diagnostics::OK)
            {
                std::cerr << "Native2D step failed\n";
                return 1;
            }
            pose = robot.Snapshot();
        }
        const Clock::time_point now = Clock::now();
        if (now >= nextPublish)
        {
            Telemetry message;
            message.x_m = pose.x_m;
            message.y_m = pose.y_m;
            message.heading_rad = pose.heading_rad;
            message.wheel_velocity_radps = pose.wheelVelocity_radps;
            if (publisher->Publish(message) != Diagnostics::OK)
            {
                std::cerr << "Could not publish robot telemetry\n";
            }
            nextPublish = now + telemetryPeriod;
        }
        if (now >= nextReport)
        {
            std::cout << "Pose: x=" << pose.x_m << " m, y=" << pose.y_m
                      << " m, heading=" << pose.heading_rad << " rad" << std::endl;
            nextReport = now + reportPeriod;
        }
        nextTick += tick;
        if (nextTick <= now)
        {
            nextTick = now + tick;
        }
    }
}
