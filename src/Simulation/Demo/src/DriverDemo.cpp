#include <zlac8015d/ZLAC8015DDriver.hpp>
#include <motor_interfaces/srv/exchange_rtu.hpp>
#include <communication/Communicator.hpp>
#include <chrono>
#include <iostream>
#include <thread>

namespace
{
    using namespace HitchHike::HAL;
    using namespace std::chrono_literals;
    using ExchangeRtu = motor_interfaces::srv::ExchangeRtu;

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
    using HitchHike::Diagnostics::OK;
    Communicator comm;
    if (comm.InstallCommunicatorApp<RosCommunicatorApp>("ros") != OK)
    {
        return 1;
    }
    RosCommunicatorApp* app = comm.GetCommunicatorApp<RosCommunicatorApp>("ros");
    if (!app || app->Setup(argc, argv) != OK || app->Login("zlac8015d_driver_demo") != OK ||
        app->CreateClient<ExchangeRtu>("exchange_rtu") != OK)
    {
        std::cerr << "Could not initialize the RTU client\n";
        return 1;
    }
    const auto client = app->GetClient<ExchangeRtu>("exchange_rtu");
    if (!client || !client->WaitForService(5s))
    {
        std::cerr << "RTU service unavailable; start simulator_node first\n";
        return 1;
    }
    ModbusRtuClient rtu([&](std::span<const std::uint8_t> frame) -> Frame
    {
        ExchangeRtu::Request request;
        request.request_frame.assign(frame.begin(), frame.end());
        const auto response = client->Request(request, 1s);
        if (!response)
        {
            return {};
        }
        return {response->response_frame.begin(), response->response_frame.end()};
    });
    const ZLAC8015DDriver driver(rtu, 1);
    return RunDemo(driver) ? 0 : 1;
}
