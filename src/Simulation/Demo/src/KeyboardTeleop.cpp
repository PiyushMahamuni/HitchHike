#include "DriveConfig.hpp"
#include <communication/Communicator.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <cerrno>
#include <iostream>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace
{
    class KeyboardMode
    {
    public:
        KeyboardMode()
        {
            if (tcgetattr(STDIN_FILENO, &saved) == 0)
            {
                termios settings = saved;
                settings.c_lflag &= ~(ICANON | ECHO);
                settings.c_cc[VMIN] = 1;
                settings.c_cc[VTIME] = 0;
                active = tcsetattr(STDIN_FILENO, TCSANOW, &settings) == 0;
            }
        }

        ~KeyboardMode()
        {
            if (active)
            {
                tcsetattr(STDIN_FILENO, TCSANOW, &saved);
            }
        }

        bool IsActive() const { return active; }

    private:
        termios saved{};
        bool active = false;
    };
}

int main(int argc, char** argv)
{
    using namespace HitchHike::Communication;
    using HitchHike::Diagnostics::OK;
    using HitchHike::Simulation::Demo::TwistTopic;
    using Twist = geometry_msgs::msg::Twist;
    constexpr double linearSpeed_mps = 0.35;
    constexpr double turnSpeed_radps = 1.5;
    constexpr int pollTimeout_ms = 100;

    Communicator comm;
    if (comm.InstallCommunicatorApp<RosCommunicatorApp>("teleop") != OK)
    {
        return 1;
    }
    RosCommunicatorApp* app = comm.GetCommunicatorApp<RosCommunicatorApp>("teleop");
    if (!app || app->Setup(argc, argv) != OK || app->Login("keyboard_teleop") != OK ||
        app->CreatePublisher<Twist>(TwistTopic) != OK)
    {
        std::cerr << "Could not start the Twist publisher\n";
        return 1;
    }
    const std::shared_ptr<RosPublisher<Twist>> publisher = app->GetPublisher<Twist>(TwistTopic);
    if (!publisher)
    {
        return 1;
    }
    const KeyboardMode keyboard;
    if (!keyboard.IsActive())
    {
        std::cerr << "Keyboard teleop needs an interactive terminal\n";
        return 1;
    }
    std::cout << "Hold W/S to move, A/D to turn. Space stops; Q quits." << std::endl;
    bool failed = false;
    while (comm.IsRunning())
    {
        pollfd input{STDIN_FILENO, POLLIN, 0};
        const int ready = poll(&input, 1, pollTimeout_ms);
        if (ready < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            failed = true;
            break;
        }
        if (ready == 0)
        {
            continue;
        }
        char key{};
        if (!(input.revents & POLLIN) || read(STDIN_FILENO, &key, sizeof(key)) != sizeof(key) || key == 'q')
        {
            break;
        }
        Twist twist;
        switch (key)
        {
            case 'w': twist.linear.x = linearSpeed_mps; break;
            case 's': twist.linear.x = -linearSpeed_mps; break;
            case 'a': twist.angular.z = turnSpeed_radps; break;
            case 'd': twist.angular.z = -turnSpeed_radps; break;
            case ' ': break;
            default: continue;
        }
        if (publisher->Publish(twist) != OK)
        {
            failed = true;
            break;
        }
    }
    publisher->Publish(Twist{});
    return failed ? 1 : 0;
}
