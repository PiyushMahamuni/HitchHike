#include <communication/Communicator.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <chrono>
#include <iostream>
#include <syncstream>
#include <thread>

using namespace HitchHike::Communication;
using namespace HitchHike::Diagnostics;
using namespace std::chrono_literals;
using Trigger = std_srvs::srv::Trigger;

int main(int argc, char ** argv)
{
    Communicator comm;
    if (comm.InstallCommunicatorApp<RosCommunicatorApp>("ros") != OK) {return 1;}

    auto * app = comm.GetCommunicatorApp<RosCommunicatorApp>("ros");
    if (app == nullptr || app->Setup(argc, argv) != OK ||
        app->Login("async_callback_client") != OK ||
        app->CreateClient<Trigger>("/trigger") != OK)
    {
        std::cerr << "Could not set up the async client\n";
        return 1;
    }

    auto client = app->GetClient<Trigger>("/trigger");
    if (client == nullptr) {return 1;}

    const bool serviceReady = client->WaitForService(2s);
    if (!serviceReady)
    {
        std::cout << "Service not discovered; submitting anyway to demonstrate timeout\n";
    }

    // The companion service example takes ten seconds to respond.
    const auto timeout = serviceReady ? 1s : 3s;
    auto handle = client->AsyncRequest(Trigger::Request{}, timeout,
        [](const Trigger::Response & response) {
            std::osyncstream(std::cout) << "[response callback] success: " << std::boolalpha
                                       << response.success << ", message: " << response.message << '\n';
        },
        [] {
            std::osyncstream(std::cout) << "[timeout callback] No response before the deadline\n";
        });

    auto result = handle.Poll();
    while (result.IsPending())
    {
        std::osyncstream(std::cout) << "[main] Request pending\n";
        std::this_thread::sleep_for(250ms);
        result = handle.Poll();
    }

    if (result.IsCompleted())
    {
        std::osyncstream(std::cout) << "[main] Request completed\n";
        return 0;
    }
    if (result.IsTimedOut())
    {
        std::osyncstream(std::cout) << "[main] Request timed out\n";
    }
    else if (result.IsCancelled())
    {
        std::osyncstream(std::cout) << "[main] Request cancelled\n";
    }
    else
    {
        std::osyncstream(std::cout) << "[main] Request failed\n";
    }
    return 1;
}
