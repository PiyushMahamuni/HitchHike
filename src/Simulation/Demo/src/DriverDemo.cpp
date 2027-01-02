#include "DriveConfig.hpp"
#include <zlac8015d/ZLAC8015DDriver.hpp>
#include <communication/Communicator.hpp>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
    using namespace HitchHike::HAL;
    using namespace std::chrono_literals;

    bool RunDemo(const ZLAC8015DDriver& driver)
    {
        const auto check = [](ModbusRtuClient::Result result, const char* operation)
        {
            if (result.status == ModbusRtuClient::Status::Ok)
            {
                return true;
            }
            std::cerr << operation << " failed (status " << static_cast<int>(result.status)
                      << ", Modbus exception " << static_cast<unsigned>(result.exceptionCode) << ")\n";
            return false;
        };
        const auto feedback = [&](const char* phase, double left_rpm, double right_rpm)
        {
            std::array<ZLAC8015DDriver::WheelFeedback, 2> wheels{};
            if (!check(driver.ReadFeedback(wheels), "Read feedback"))
            {
                return false;
            }
            std::cout << phase << ": left " << wheels[0].velocity_rpm << " RPM / "
                      << wheels[0].position_counts << " counts; right " << wheels[1].velocity_rpm
                      << " RPM / " << wheels[1].position_counts << " counts\n";
            if (wheels[0].velocity_rpm != left_rpm || wheels[1].velocity_rpm != right_rpm)
            {
                std::cerr << "Unexpected " << phase << " wheel speeds\n";
                return false;
            }
            return true;
        };
        if (!check(driver.SelectVelocityMode(), "Select velocity mode") ||
            !check(driver.Enable(), "Enable"))
        {
            return false;
        }
        bool motionOk = check(driver.SetWheelSpeeds(60, 60), "Drive straight");
        if (motionOk)
        {
            std::this_thread::sleep_for(1s);
            motionOk = feedback("Straight", 60, 60) &&
                check(driver.SetWheelSpeeds(-60, 60), "Turn in place");
        }
        if (motionOk)
        {
            std::this_thread::sleep_for(1s);
            motionOk = feedback("Turn", -60, 60);
        }
        const bool stopped = check(driver.Stop(), "Stop");
        if (!stopped)
        {
            return false;
        }
        std::this_thread::sleep_for(100ms);
        return feedback("Stopped", 0, 0) && motionOk;
    }
}

int main(int argc, char** argv)
{
    using namespace HitchHike::HAL;
    using namespace HitchHike::Communication;
    using namespace HitchHike::Simulation::Demo;
    Communicator comm;
    try
    {
        ModbusRtuClient rtu{ModbusInterface{ModbusInterfaceRosSimulation{comm, argc, argv, SerialBus}}};
        const ZLAC8015DDriver driver(rtu, ModbusUnit);
        return RunDemo(driver) ? 0 : 1;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
