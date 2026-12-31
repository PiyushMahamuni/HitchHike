#include <communication/Communicator.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <diagnostics/Status.hpp>
#include <chrono>
#include <thread>

using namespace HitchHike::Communication;
using namespace HitchHike::Diagnostics;
using CommunicationBackend = RosCommunicatorApp;

static std_srvs::srv::Trigger::Response onTrigger(const std_srvs::srv::Trigger::Request &)
{
    std_srvs::srv::Trigger::Response res;
    res.success = true;
    res.message = "Whatzupp!";
    std::this_thread::sleep_for(std::chrono::seconds(10));
    return res;
}

int main(int argc, char ** argv)
{
    Communicator comm;

    if (comm.InstallCommunicatorApp<CommunicationBackend>("ros") != OK) {return -1;}

    auto * app = comm.GetCommunicatorApp<CommunicationBackend>("ros");
    if (app == nullptr) {return -1;}

    app->Setup(argc, argv);
    app->Login("service");
    app->CreateService<std_srvs::srv::Trigger>("/trigger", onTrigger);

    while (comm.IsRunning()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    return 0;
}
