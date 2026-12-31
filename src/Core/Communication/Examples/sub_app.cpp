#include <communication/Communicator.hpp>
#include <std_msgs/msg/string.hpp>
#include <rclcpp/logging.hpp>
#include <chrono>
#include <thread>

using namespace HitchHike::Communication;
using namespace HitchHike::Diagnostics;
using CommunicationBackend = RosCommunicatorApp;

int main(int argc, char ** argv)
{
    Communicator comm;
    comm.InstallCommunicatorApp<CommunicationBackend>("ros");

    auto * app = comm.GetCommunicatorApp<CommunicationBackend>("ros");
    app->Setup(argc, argv);
    app->Login("sub_node");

    auto cb = [](const std_msgs::msg::String & msg) -> STATUS {
            RCLCPP_INFO(rclcpp::get_logger("sub_app"), "Received: '%s'", msg.data.c_str());
            return OK;
        };
    app->CreateSubscriber<std_msgs::msg::String>("/HitchHike/test/chatter", cb);

    while (comm.IsRunning()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    return 0;
}
