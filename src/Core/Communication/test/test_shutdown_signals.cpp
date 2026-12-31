#include <communication/Communicator.hpp>
#include <gtest/gtest.h>
#include <csignal>

using HitchHike::Communication::Communicator;
using HitchHike::Communication::RosCommunicatorApp;

TEST(ShutdownSignals, ShareShutdownAcrossCommunicatorsAndRestorePreviousHandlers)
{
    for (const int signal : {SIGINT, SIGTERM})
    {
        struct sigaction previous {};
        ASSERT_EQ(sigaction(signal, nullptr, &previous), 0);
        {
            Communicator root;
            ASSERT_TRUE(root.IsRunning());
            RosCommunicatorApp app;
            ASSERT_EQ(app.Setup(0, nullptr), HitchHike::Diagnostics::OK);
            {
                Communicator peer;
                ASSERT_EQ(std::raise(signal), 0);
                EXPECT_FALSE(peer.IsRunning());
                EXPECT_FALSE(root.IsRunning());
                EXPECT_TRUE(rclcpp::ok());
            }
            Communicator latePeer;
            EXPECT_FALSE(latePeer.IsRunning());
        }
        struct sigaction restored {};
        ASSERT_EQ(sigaction(signal, nullptr, &restored), 0);
        EXPECT_EQ(restored.sa_handler, previous.sa_handler);
    }
}
