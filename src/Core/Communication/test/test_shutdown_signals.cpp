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
            using Trigger = std_srvs::srv::Trigger;
            ASSERT_EQ(root.InstallCommunicatorApp<RosCommunicatorApp>("ros"), HitchHike::Diagnostics::OK);
            RosCommunicatorApp & app = *root.GetCommunicatorApp<RosCommunicatorApp>("ros");
            ASSERT_EQ(app.Setup(0, nullptr), HitchHike::Diagnostics::OK);
            {
                ASSERT_EQ(app.Login("shutdown_test"), HitchHike::Diagnostics::OK);
                ASSERT_EQ(app.CreateClient<Trigger>("absent_service"), HitchHike::Diagnostics::OK);
                auto client = app.GetClient<Trigger>("absent_service");
                auto request = client->AsyncRequest(Trigger::Request{}, std::chrono::seconds(30));
                ASSERT_TRUE(request.IsPending());
                Communicator peer;
                ASSERT_EQ(std::raise(signal), 0);
                EXPECT_FALSE(peer.IsRunning());
                EXPECT_FALSE(root.IsRunning());
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
                while (request.IsPending() && std::chrono::steady_clock::now() < deadline)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                EXPECT_FALSE(request.IsPending());
                EXPECT_TRUE(std::holds_alternative<HitchHike::Communication::Request::Cancelled>(request.Poll()));
                EXPECT_TRUE(client->AsyncRequest(Trigger::Request{}, std::chrono::seconds(30)).IsCancelled());
                EXPECT_TRUE(peer.GetStopToken().stop_requested());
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
