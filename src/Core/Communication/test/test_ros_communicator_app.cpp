#include <gtest/gtest.h>
#include <communication/Communicator.hpp>
#include <std_msgs/msg/int32.hpp>
#include <std_srvs/srv/set_bool.hpp>
#include <chrono>
#include <future>
#include <memory>
#include <thread>

using HitchHike::Communication::Communicator;
using HitchHike::Communication::RosCommunicatorApp;
using namespace HitchHike::Diagnostics;
using namespace std::chrono_literals;

// Shared app for all tests. Login/Logout provide per-test node isolation.
// Multiple RosCommunicatorApp instances are safe — RclcppHandle manages the
// rclcpp context via reference counting (see RclcppHandle tests below).
static RosCommunicatorApp * gApp = nullptr;

// ─── Fixture ──────────────────────────────────────────────────────────────────

class RosCommunicatorAppTest : public ::testing::Test
{
protected:
    void SetUp() override   {ASSERT_EQ(gApp->Login("test_node"), OK);}
    void TearDown() override {gApp->Logout();}
};

// ─── Lifecycle ────────────────────────────────────────────────────────────────

TEST(Lifecycle, LoginLogout)
{
    EXPECT_EQ(gApp->Login("lifecycle_node"), OK);
    EXPECT_EQ(gApp->Logout(), OK);
    EXPECT_EQ(gApp->Logout(), OK);   // idempotent
}

TEST_F(RosCommunicatorAppTest, ManagementFromAnotherThreadLeavesSessionIntact)
{
    using Msg = std_msgs::msg::Int32;
    using Srv = std_srvs::srv::Trigger;
    ASSERT_EQ(gApp->CreatePublisher<Msg>("owned"), OK);
    ASSERT_EQ(gApp->CreateClient<Srv>("owned_client"), OK);
    std::thread worker([]
    {
        EXPECT_EQ(gApp->Setup(0, nullptr), ERROR);
        EXPECT_EQ(gApp->Login("other"), ERROR);
        EXPECT_EQ(gApp->Logout(), ERROR);
        EXPECT_EQ(gApp->GetPublisher<Msg>("owned"), nullptr);
        EXPECT_EQ(gApp->GetClient<Srv>("owned_client"), nullptr);
        EXPECT_EQ(gApp->DeletePublisher("owned"), ERROR);
        EXPECT_EQ(gApp->DeleteClient("owned_client"), ERROR);
        EXPECT_EQ(gApp->CreatePublisher<Msg>("other"), ERROR);
    });
    worker.join();
    EXPECT_NE(gApp->GetPublisher<Msg>("owned"), nullptr);
    EXPECT_NE(gApp->GetClient<Srv>("owned_client"), nullptr);
    EXPECT_EQ(gApp->GetPublisher<Msg>("other"), nullptr);
}

TEST(Lifecycle, LoginRequiresSetupOnThisApp)
{
    RosCommunicatorApp app;
    EXPECT_EQ(app.Login("before_setup"), UNINITIALIZED);
    ASSERT_EQ(app.Setup(0, nullptr), OK);
    EXPECT_EQ(app.Login("after_setup"), OK);
}

TEST(Lifecycle, FailedLoginCanBeRetriedAndRunningLoginPreservesSession)
{
    RosCommunicatorApp app;
    ASSERT_EQ(app.Setup(0, nullptr), OK);
    EXPECT_EQ(app.Login("invalid node name"), ERROR);
    using Msg = std_msgs::msg::Int32;
    EXPECT_EQ(app.CreatePublisher<Msg>("topic"), UNINITIALIZED);
    ASSERT_EQ(app.Login("valid_node"), OK);
    ASSERT_EQ(app.CreatePublisher<Msg>("topic"), OK);
    auto publisher = app.GetPublisher<Msg>("topic");
    EXPECT_EQ(app.Login("replacement"), ERROR);
    EXPECT_EQ(app.GetPublisher<Msg>("topic"), publisher);
}

TEST(Lifecycle, ReLogin)
{
    EXPECT_EQ(gApp->Login("relogin_node"), OK);
    EXPECT_EQ(gApp->Logout(), OK);
    EXPECT_EQ(gApp->Login("relogin_node"), OK);
    EXPECT_EQ(gApp->Logout(), OK);
}

TEST(Lifecycle, CreateBeforeLoginReturnsUninitialized)
{
    // Previous lifecycle tests always Logout() — gApp is idle here.
    auto cb = [](const std_msgs::msg::Int32 &) -> STATUS {return OK;};
    auto rcb = [](const std_srvs::srv::SetBool::Request &)
        {return std_srvs::srv::SetBool::Response{};};

    EXPECT_EQ(gApp->CreatePublisher<std_msgs::msg::Int32>("t"), UNINITIALIZED);
    EXPECT_EQ(gApp->CreateSubscriber<std_msgs::msg::Int32>("t", cb), UNINITIALIZED);
    EXPECT_EQ(gApp->CreateClient<std_srvs::srv::SetBool>("s"), UNINITIALIZED);
    EXPECT_EQ(gApp->CreateService<std_srvs::srv::SetBool>("s", rcb), UNINITIALIZED);
}

// ─── Publisher ────────────────────────────────────────────────────────────────

TEST_F(RosCommunicatorAppTest, CreateDeletePublisher)
{
    EXPECT_EQ(gApp->CreatePublisher<std_msgs::msg::Int32>("/pub_test/topic"), OK);
    EXPECT_EQ(gApp->DeletePublisher("/pub_test/topic"), OK);
    EXPECT_EQ(gApp->DeletePublisher("/pub_test/topic"), ERROR);
}

TEST_F(RosCommunicatorAppTest, PublisherRejectsWrongTypeAndDuplicateName)
{
    const std::string name = "/typed_publisher";
    ASSERT_EQ(gApp->CreatePublisher<std_msgs::msg::Int32>(name), OK);
    auto original = gApp->GetPublisher<std_msgs::msg::Int32>(name);
    ASSERT_NE(original, nullptr);
    EXPECT_EQ(gApp->GetPublisher<std_msgs::msg::Empty>(name), nullptr);
    EXPECT_EQ(gApp->CreatePublisher<std_msgs::msg::Int32>(name), ERROR);
    EXPECT_EQ(gApp->CreatePublisher<std_msgs::msg::Empty>(name), ERROR);
    EXPECT_EQ(gApp->GetPublisher<std_msgs::msg::Int32>(name), original);
    EXPECT_EQ(gApp->DeletePublisher(name), OK);
    EXPECT_EQ(gApp->GetPublisher<std_msgs::msg::Int32>(name), nullptr);
}

TEST_F(RosCommunicatorAppTest, DeleteMissingPublisherReturnsError)
{
    EXPECT_EQ(gApp->DeletePublisher("nonexistent"), ERROR);
}

// ─── Subscriber ───────────────────────────────────────────────────────────────

TEST_F(RosCommunicatorAppTest, CreateDeleteSubscriber)
{
    auto cb = [](const std_msgs::msg::Int32 &) -> STATUS {return OK;};
    EXPECT_EQ(gApp->CreateSubscriber<std_msgs::msg::Int32>("/sub_test/topic", cb), OK);
    EXPECT_EQ(gApp->DeleteSubscriber("/sub_test/topic"), OK);
    EXPECT_EQ(gApp->DeleteSubscriber("/sub_test/topic"), ERROR);
}

TEST_F(RosCommunicatorAppTest, DeleteMissingSubscriberReturnsError)
{
    EXPECT_EQ(gApp->DeleteSubscriber("nonexistent"), ERROR);
}

// ─── Pub/Sub roundtrip ────────────────────────────────────────────────────────

TEST_F(RosCommunicatorAppTest, SubscriberReceivesMessage)
{
    constexpr int32_t kValue = 42;
    auto promise = std::make_shared<std::promise<int32_t>>();
    auto future = promise->get_future();

    auto cb = [promise](const std_msgs::msg::Int32 & msg) -> STATUS {
            try {
                promise->set_value(msg.data);
            } catch (...) {
            }
            return OK;
        };

    ASSERT_EQ(gApp->CreateSubscriber<std_msgs::msg::Int32>("/pubsub_test/sub", cb), OK);

    auto helper = std::make_shared<rclcpp::Node>("helper_pub");
    auto pub = helper->create_publisher<std_msgs::msg::Int32>("/pubsub_test/sub", 10);

    std::this_thread::sleep_for(200ms);

    std_msgs::msg::Int32 msg;
    msg.data = kValue;
    pub->publish(msg);

    ASSERT_EQ(future.wait_for(2s), std::future_status::ready);
    EXPECT_EQ(future.get(), kValue);
}

TEST_F(RosCommunicatorAppTest, PublisherSendsMessage)
{
    constexpr int32_t kValue = 99;
    auto promise = std::make_shared<std::promise<int32_t>>();
    auto future = promise->get_future();

    auto helper = std::make_shared<rclcpp::Node>("helper_sub");
    auto sub = helper->create_subscription<std_msgs::msg::Int32>(
        "/pubsub_test/pub", 10,
        [promise](std_msgs::msg::Int32::ConstSharedPtr msg) {
            try {
                promise->set_value(msg->data);
            } catch (...) {
            }
        });

    rclcpp::executors::SingleThreadedExecutor exec;
    exec.add_node(helper);
    std::thread helper_thread([&exec] {exec.spin();});

    ASSERT_EQ(gApp->CreatePublisher<std_msgs::msg::Int32>("/pubsub_test/pub"), OK);

    std::this_thread::sleep_for(200ms);

    std_msgs::msg::Int32 msg;
    msg.data = kValue;
    auto pub = gApp->GetPublisher<std_msgs::msg::Int32>("/pubsub_test/pub");
    ASSERT_NE(pub, nullptr);
    pub->Publish(msg);

    auto status = future.wait_for(2s);

    exec.cancel();
    helper_thread.join();

    ASSERT_EQ(status, std::future_status::ready);
    EXPECT_EQ(future.get(), kValue);
}

// ─── Service ──────────────────────────────────────────────────────────────────

TEST_F(RosCommunicatorAppTest, CreateDeleteService)
{
    auto rcb = [](const std_srvs::srv::SetBool::Request &)
        {return std_srvs::srv::SetBool::Response{};};
    EXPECT_EQ(gApp->CreateService<std_srvs::srv::SetBool>("/svc_test/create", rcb), OK);
    EXPECT_EQ(gApp->DeleterService("/svc_test/create"), OK);
    EXPECT_EQ(gApp->DeleterService("/svc_test/create"), ERROR);
}

TEST_F(RosCommunicatorAppTest, DeleteMissingServiceReturnsError)
{
    EXPECT_EQ(gApp->DeleterService("nonexistent"), ERROR);
}

// ─── Client ───────────────────────────────────────────────────────────────────

TEST_F(RosCommunicatorAppTest, CreateDeleteClient)
{
    EXPECT_EQ(gApp->CreateClient<std_srvs::srv::SetBool>("/client_test/svc"), OK);
    EXPECT_EQ(gApp->DeleteClient("/client_test/svc"), OK);
    EXPECT_EQ(gApp->DeleteClient("/client_test/svc"), ERROR);
}

TEST_F(RosCommunicatorAppTest, ClientRejectsWrongTypeAndDuplicateName)
{
    const std::string name = "/typed_client";
    ASSERT_EQ(gApp->CreateClient<std_srvs::srv::SetBool>(name), OK);
    auto original = gApp->GetClient<std_srvs::srv::SetBool>(name);
    ASSERT_NE(original, nullptr);
    EXPECT_EQ(gApp->GetClient<std_srvs::srv::Trigger>(name), nullptr);
    EXPECT_EQ(gApp->CreateClient<std_srvs::srv::SetBool>(name), ERROR);
    EXPECT_EQ(gApp->CreateClient<std_srvs::srv::Trigger>(name), ERROR);
    EXPECT_EQ(gApp->GetClient<std_srvs::srv::SetBool>(name), original);
    EXPECT_EQ(gApp->DeleteClient(name), OK);
    EXPECT_EQ(gApp->GetClient<std_srvs::srv::SetBool>(name), nullptr);
}

TEST_F(RosCommunicatorAppTest, DeleteMissingClientReturnsError)
{
    EXPECT_EQ(gApp->DeleteClient("nonexistent"), ERROR);
}

namespace Request = HitchHike::Communication::Request;
using Trigger = std_srvs::srv::Trigger;

TEST_F(RosCommunicatorAppTest, AsyncCompletionPreservesApplicationFailure)
{
    ASSERT_EQ(gApp->CreateService<Trigger>("/async_result", [](const Trigger::Request &) {
        Trigger::Response response;
        response.success = false;
        response.message = "rejected";
        return response;
    }), OK);
    ASSERT_EQ(gApp->CreateClient<Trigger>("/async_result"), OK);
    auto client = gApp->GetClient<Trigger>("/async_result");
    ASSERT_TRUE(client->WaitForService(2s));
    int responses = 0;
    auto request = client->AsyncRequest(Trigger::Request{}, 2s,
        [&](const Trigger::Response & response) {
            ++responses;
            EXPECT_FALSE(response.success);
            EXPECT_EQ(response.message, "rejected");
        },
        [] {ADD_FAILURE() << "Unexpected timeout";});
    const auto limit = std::chrono::steady_clock::now() + 3s;
    while (request.Poll().IsPending() &&
        std::chrono::steady_clock::now() < limit)
    {
        std::this_thread::sleep_for(5ms);
    }
    EXPECT_EQ(request.Cancel(), ERROR);
    ASSERT_EQ(gApp->Logout(), OK);
    EXPECT_EQ(responses, 1);
    for (int i = 0; i < 2; ++i)
    {
        auto result = request.Poll();
        const Trigger::Response * done = result.GetResponse();
        ASSERT_NE(done, nullptr);
        EXPECT_FALSE(done->success);
        EXPECT_EQ(done->message, "rejected");
    }
}

TEST_F(RosCommunicatorAppTest, AsyncCancellationIsPerRequestAndPerClient)
{
    ASSERT_EQ(gApp->CreateClient<Trigger>("/async_missing"), OK);
    auto client = gApp->GetClient<Trigger>("/async_missing");
    auto first = client->AsyncRequest(Trigger::Request{}, 30s,
        [](const Trigger::Response &) {ADD_FAILURE() << "Unexpected response";},
        [] {ADD_FAILURE() << "Unexpected timeout";});
    auto second = client->AsyncRequest(Trigger::Request{}, 30s);
    EXPECT_EQ(first.Cancel(), OK);
    EXPECT_EQ(first.Cancel(), ERROR);
    EXPECT_TRUE(first.Poll().IsCancelled());
    EXPECT_TRUE(second.Poll().IsPending());
    ASSERT_EQ(gApp->DeleteClient("/async_missing"), OK);
    EXPECT_TRUE(second.Poll().IsCancelled());
    EXPECT_TRUE(client->AsyncRequest(Trigger::Request{}, 30s).Poll().IsCancelled());

    ASSERT_EQ(gApp->CreateClient<Trigger>("/async_missing"), OK);
    auto third = gApp->GetClient<Trigger>("/async_missing")->AsyncRequest(Trigger::Request{}, 30s);
    ASSERT_EQ(gApp->Logout(), OK);
    EXPECT_TRUE(third.Poll().IsCancelled());
}

TEST_F(RosCommunicatorAppTest, AsyncCleanupWithoutPolling)
{
    auto node = std::make_shared<rclcpp::Node>("async_cleanup");
    auto raw = node->create_client<Trigger>("/async_cleanup_missing");
    HitchHike::Communication::RosClient<Trigger> client(raw, node, {});
    {
        auto abandoned = client.AsyncRequest(Trigger::Request{}, 30s);
        ASSERT_TRUE(abandoned.Poll().IsPending());
    }
    EXPECT_EQ(raw->prune_pending_requests(), 0u);

    int timeouts = 0;
    auto request = client.AsyncRequest(Trigger::Request{}, 10ms,
        [](const Trigger::Response &) {ADD_FAILURE() << "Unexpected response";},
        [&] {++timeouts;});
    std::this_thread::sleep_for(30ms);
    rclcpp::spin_some(node);
    EXPECT_EQ(timeouts, 1);
    EXPECT_EQ(raw->prune_pending_requests(), 0u);
    EXPECT_TRUE(request.Poll().IsTimedOut());
    EXPECT_EQ(request.Cancel(), ERROR);
    EXPECT_EQ(timeouts, 1);
    auto immediate = client.AsyncRequest(Trigger::Request{}, 0ms, {}, [&] {++timeouts;});
    EXPECT_TRUE(immediate.IsTimedOut());
    EXPECT_EQ(timeouts, 2);
}

// ─── Service roundtrip ────────────────────────────────────────────────────────

TEST_F(RosCommunicatorAppTest, ServiceRoundTrip)
{
    auto rcb = [](const std_srvs::srv::SetBool::Request & req) {
            std_srvs::srv::SetBool::Response res;
            res.success = req.data;
            res.message = req.data ? "on" : "off";
            return res;
        };
    ASSERT_EQ(gApp->CreateService<std_srvs::srv::SetBool>("/svc_test/roundtrip", rcb), OK);

    auto helper = std::make_shared<rclcpp::Node>("helper_client");
    auto client = helper->create_client<std_srvs::srv::SetBool>("/svc_test/roundtrip");

    rclcpp::executors::SingleThreadedExecutor exec;
    exec.add_node(helper);
    std::thread helper_thread([&exec] {exec.spin();});

    auto cleanup = [&] {
            exec.cancel();
            if (helper_thread.joinable()) {helper_thread.join();}
        };

    if (!client->wait_for_service(2s)) {
        cleanup();
        FAIL() << "Service not available within timeout";
        return;
    }

    auto request = std::make_shared<std_srvs::srv::SetBool::Request>();
    request->data = true;
    auto future = client->async_send_request(request);
    auto fut_status = future.wait_for(2s);

    cleanup();

    ASSERT_EQ(fut_status, std::future_status::ready);
    auto response = future.get();
    EXPECT_TRUE(response->success);
    EXPECT_EQ(response->message, std::string("on"));
}

// ─── RclcppHandle ─────────────────────────────────────────────────────────────
// gApp already holds refcount = 1 (Setup called in main).
// Each test below creates additional apps, verifies correct behaviour, and
// must leave the refcount exactly as it found it.

TEST(RclcppHandle, SetupIsIdempotent)
{
    // Calling Setup() twice on the same instance must not double-acquire.
    // If it did, ~app would decrement only once and the refcount would leak,
    // eventually preventing rclcpp::shutdown from being called at process exit.
    RosCommunicatorApp app;
    EXPECT_EQ(app.Setup(0, nullptr), OK);
    EXPECT_EQ(app.Setup(0, nullptr), OK);
    EXPECT_EQ(app.Login("rclcpp_handle_idempotent"), OK);
    EXPECT_EQ(app.Logout(), OK);
    // ~app: one release (not two) → refcount returns to 1
}

TEST(RclcppHandle, SecondSetupIsNoOp)
{
    // A second app calling Setup() must not re-call rclcpp::init (which would
    // throw). Functional use of the second app must work normally.
    RosCommunicatorApp app;
    EXPECT_EQ(app.Setup(0, nullptr), OK);
    EXPECT_EQ(app.Login("rclcpp_handle_second"), OK);
    EXPECT_EQ(app.CreatePublisher<std_msgs::msg::Int32>("/rclcpp_handle/second"), OK);
    EXPECT_NE(app.GetPublisher<std_msgs::msg::Int32>("/rclcpp_handle/second"), nullptr);
    EXPECT_EQ(app.Logout(), OK);
    // ~app: refcount 2→1, no shutdown
}

TEST(RclcppHandle, FirstDestroyedDoesNotShutdownContext)
{
    // Destroy an inner app while an outer app is still alive.
    // The context must remain live so the outer app keeps working.
    RosCommunicatorApp outer;
    EXPECT_EQ(outer.Setup(0, nullptr), OK);
    EXPECT_EQ(outer.Login("rclcpp_handle_outer"), OK);
    EXPECT_EQ(outer.CreatePublisher<std_msgs::msg::Int32>("/rclcpp_handle/outer"), OK);

    {
        RosCommunicatorApp inner;
        EXPECT_EQ(inner.Setup(0, nullptr), OK);
        EXPECT_EQ(inner.Login("rclcpp_handle_inner"), OK);
        EXPECT_EQ(inner.CreatePublisher<std_msgs::msg::Int32>("/rclcpp_handle/inner"), OK);
        // ~inner: refcount 3→2, rclcpp::shutdown NOT called
    }

    // outer must remain fully functional after inner was destroyed
    EXPECT_NE(outer.GetPublisher<std_msgs::msg::Int32>("/rclcpp_handle/outer"), nullptr);
    EXPECT_EQ(outer.Logout(), OK);
    // ~outer: refcount 2→1, no shutdown. gApp still holds the last reference.
}

// ─── Entry point ──────────────────────────────────────────────────────────────

int main(int argc, char ** argv)
{
    Communicator comm;
    comm.InstallCommunicatorApp<RosCommunicatorApp>("ros");
    gApp = comm.GetCommunicatorApp<RosCommunicatorApp>("ros");
    gApp->Setup(argc, argv);   // acquires rclcpp context (refcount → 1)

    ::testing::InitGoogleTest(&argc, argv);
    int result = RUN_ALL_TESTS();

    // comm goes out of scope → ~Communicator → ~RosCommunicatorApp
    //   → Logout() + rclcpp::shutdown()
    return result;
}
