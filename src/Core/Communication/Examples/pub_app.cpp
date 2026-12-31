#include <communication/Communicator.hpp>
#include <std_msgs/msg/string.hpp>
#include <rclcpp/logging.hpp>
#include <chrono>
#include <string>
#include <thread>

using namespace HitchHike::Communication;
using CommunicationBackend = RosCommunicatorApp;

int main(int argc, char ** argv)
{
    Communicator comm;
    comm.InstallCommunicatorApp<CommunicationBackend>("ros");

    auto * app = comm.GetCommunicatorApp<CommunicationBackend>("ros");
    app->Setup(argc, argv);
    app->Login("pub_node");
    app->CreatePublisher<std_msgs::msg::String>("/HitchHike/test/chatter");

    auto pub = app->GetPublisher<std_msgs::msg::String>("/HitchHike/test/chatter");

    int count = 0;
    while (comm.IsRunning()) {
        std_msgs::msg::String msg;
        msg.data = "hello " + std::to_string(count++);
        pub->Publish(msg);
        RCLCPP_INFO(rclcpp::get_logger("pub_app"), "Published: '%s'", msg.data.c_str());
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    return 0;
}
