#include "DriveConfig.hpp"
#include <communication/Communicator.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <zlac8015d/ZLAC8015DDriver.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <iostream>
#include <mutex>
#include <numbers>
#include <thread>

namespace
{
    using namespace HitchHike::Simulation::Demo;
    using Twist = geometry_msgs::msg::Twist;
    using Clock = std::chrono::steady_clock;
    using WheelSpeeds = std::array<std::int16_t, 2>;

    WheelSpeeds ToWheelSpeeds(const Twist& twist)
    {
        constexpr long double maxTarget_rpm = 3000;
        constexpr long double rpmPerMetrePerSecond = 60 / (std::numbers::pi_v<long double> * WheelDiameter_m);
        const long double linear_mps = twist.linear.x;
        const long double turn_mps = static_cast<long double>(twist.angular.z) * TrackWidth_m / 2;
        const long double left_rpm = (linear_mps - turn_mps) * rpmPerMetrePerSecond;
        const long double right_rpm = (linear_mps + turn_mps) * rpmPerMetrePerSecond;
        const long double peak_rpm = std::max({maxTarget_rpm, std::abs(left_rpm), std::abs(right_rpm)});
        const long double scale = maxTarget_rpm / peak_rpm;
        return {static_cast<std::int16_t>(std::lround(left_rpm * scale)),
                static_cast<std::int16_t>(std::lround(right_rpm * scale))};
    }
}

int main(int argc, char** argv)
{
    using namespace HitchHike;
    using namespace HitchHike::Communication;
    using namespace HitchHike::HAL;
    using namespace std::chrono_literals;
    using Status = ModbusRtuClient::Status;

    std::mutex commandMutex;
    WheelSpeeds requested{};
    Clock::time_point received{};
    Communicator comm;
    try
    {
        ModbusRtuClient rtu{ModbusInterface{ModbusInterfaceRosSimulation{comm, argc, argv, SerialBus}}};
        ZLAC8015DDriver driver(rtu, ModbusUnit);
        RosCommunicatorApp* app =
            comm.GetCommunicatorApp<RosCommunicatorApp>(ModbusInterfaceRosSimulation::BridgeAppName);
        if (!app || app->CreateSubscriber<Twist>(TwistTopic, [&](const Twist& twist)
        {
            const bool valid = std::isfinite(twist.linear.x) && std::isfinite(twist.angular.z);
            const std::lock_guard<std::mutex> lock(commandMutex);
            requested = valid ? ToWheelSpeeds(twist) : WheelSpeeds{};
            received = Clock::now();
            return valid ? Diagnostics::OK : Diagnostics::DATA_INVALID;
        }) != Diagnostics::OK ||
            driver.SelectVelocityMode().status != Status::Ok ||
            driver.Stop().status != Status::Ok ||
            driver.Enable().status != Status::Ok)
        {
            std::cerr << "Could not initialize the robot controller\n";
            return 1;
        }

        std::cout << "Listening for Twist on " << TwistTopic << std::endl;
        WheelSpeeds sent{};
        while (comm.IsRunning())
        {
            WheelSpeeds target{};
            {
                const std::lock_guard<std::mutex> lock(commandMutex);
                if (Clock::now() - received < CommandTimeout)
                {
                    target = requested;
                }
            }
            if (target != sent)
            {
                if (driver.SetWheelSpeeds(target[0], target[1]).status != Status::Ok)
                {
                    std::cerr << "Could not write wheel speeds; requesting stop\n";
                    if (driver.Stop().status != Status::Ok)
                    {
                        std::cerr << "Stop was not acknowledged\n";
                    }
                    return 1;
                }
                sent = target;
            }
            std::this_thread::sleep_for(20ms);
        }
        if (driver.Stop().status != Status::Ok)
        {
            std::cerr << "Shutdown stop was not acknowledged\n";
            return 1;
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
