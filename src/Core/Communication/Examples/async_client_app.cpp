#include <communication/Communicator.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <chrono>
#include <iostream>
#include <thread>

using namespace HitchHike::Communication;
using namespace HitchHike::Diagnostics;
using CommunicationBackend = RosCommunicatorApp;

int main(int argc, char ** argv)
{
    Communicator comm;

    if (comm.InstallCommunicatorApp<CommunicationBackend>("ros") != OK) {return -1;}

    auto * app = comm.GetCommunicatorApp<CommunicationBackend>("ros");
    if (app == nullptr) {return -1;}

    app->Setup(argc, argv);
    app->Login("client");
    app->CreateClient<std_srvs::srv::Trigger>("/trigger");

    auto client = app->GetClient<std_srvs::srv::Trigger>("/trigger");
    if (client == nullptr) {return -1;}

    if (!client->WaitForService(std::chrono::seconds(2))) {
        std::cout << "service unavailable\n";
        return -1;
    }

    std_srvs::srv::Trigger::Request req;
    auto handle = client->AsyncRequest(req, std::chrono::seconds(15));
    while (comm.IsRunning())
    {
        auto result = handle.Poll();
        if (auto * done = std::get_if<Request::Completed<std_srvs::srv::Trigger::Response>>(&result))
        {
            std::cout << "success: " << done->response.success
                                << ", message: " << done->response.message << '\n';
            return 0;
        }
        if (!std::holds_alternative<Request::Pending>(result))
        {
            std::cerr << (std::holds_alternative<Request::TimedOut>(result) ?
                "Request timed out\n" : "Request failed or cancelled\n");
            return -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return -1;
}
