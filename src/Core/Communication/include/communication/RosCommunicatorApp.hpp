#pragma once
#include <communication/Concepts.hpp>
#include <rclcpp/rclcpp.hpp>
#include <algorithm>
#include <any>
#include <atomic>
#include <cstdint>
#include <functional>
#include <stop_token>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <std_msgs/msg/empty.hpp>
#include <std_srvs/srv/trigger.hpp>

namespace HitchHike::Communication
{

// ---------------------------------------------------------------------------
// RosPublisher<MSG> — adapter satisfying Publisher<RosPublisher<MSG>>.
// Returned by GetPublisher<MSG>(); nodes call Publish() without touching rclcpp.
// ---------------------------------------------------------------------------
template<typename MSG>
class RosPublisher
{
public:
    using MessageType = MSG;

    explicit RosPublisher(typename rclcpp::Publisher<MSG>::SharedPtr pub)
    : pPub(std::move(pub)) {}

    STATUS Publish(const MSG & msg)
    {
        pPub->publish(msg);
        return OK;
    }

private:
    typename rclcpp::Publisher<MSG>::SharedPtr pPub;
};

// ---------------------------------------------------------------------------
// RosClient<SRV> — adapter satisfying Client<RosClient<SRV>>.
// Async requests share the node executor with the other channels.
// ---------------------------------------------------------------------------
template<typename SRV>
class RosClient
{
public:
    using ServiceType = SRV;

    RosClient(
        typename rclcpp::Client<SRV>::SharedPtr client,
        std::weak_ptr<rclcpp::Node> node, std::stop_token stop)
    : node(std::move(node)), stop(stop), pClient(std::move(client)) {}

    bool WaitForService(std::chrono::nanoseconds timeout)
    {
        return pClient->wait_for_service(timeout);
    }

    std::optional<typename SRV::Response> Request(
        const typename SRV::Request & req,
        std::chrono::nanoseconds timeout)
    {
        auto future = pClient->async_send_request(
            std::make_shared<typename SRV::Request>(req)
        );
        if (future.wait_for(timeout) != std::future_status::ready)
        {
            pClient->remove_pending_request(future);
            return std::nullopt;
        }
        return *future.get();
    }

    using Response = typename SRV::Response;

    [[nodiscard]] RequestHandle<Response> AsyncRequest(
        const typename SRV::Request & req, std::chrono::nanoseconds timeout)
    {
        return AsyncRequest(req, timeout, {}, {});
    }

    [[nodiscard]] RequestHandle<Response> AsyncRequest(
        const typename SRV::Request & req, std::chrono::nanoseconds timeout,
        ResponseCallback<Response> callback, TimeoutCallback callbackOnTimeout)
    {
        std::shared_ptr<Operation> operation = std::make_shared<Operation>(
            pClient, std::move(callback), std::move(callbackOnTimeout));
        operation->Start(operation, node.lock(), stop, req, timeout);
        return RequestHandle<Response>(std::move(operation));
    }

private:
    using ClientType = rclcpp::Client<SRV>;
    class Operation final : public RequestHandle<Response>::Operation
    {
    public:
        Operation(typename ClientType::SharedPtr sender,
            ResponseCallback<Response> callback, TimeoutCallback callbackOnTimeout)
        : RequestHandle<Response>::Operation(std::move(callback), std::move(callbackOnTimeout)),
            client(std::move(sender)) {}

        void Start(std::weak_ptr<Operation> weak, const rclcpp::Node::SharedPtr & owner,
            std::stop_token stop, const typename SRV::Request & req,
            std::chrono::nanoseconds timeout)
        {
            this->StartRequest(stop, owner != nullptr, timeout,
                [&] {
                    return client->async_send_request(
                        std::make_shared<typename SRV::Request>(req),
                        [weak](typename ClientType::SharedFuture future) {
                            if (std::shared_ptr<Operation> self = weak.lock())
                            {
                                self->Respond([&future] {return *future.get();});
                            }
                        }).request_id;
                },
                [&owner](std::chrono::nanoseconds remaining, auto expire) {
                    return owner->create_wall_timer(remaining, std::move(expire));
                });
        }

    private:
        void OnFinish(std::optional<std::int64_t> requestId) noexcept override
        {
            if (requestId)
            {
                client->remove_pending_request(*requestId);
            }
            client.reset();
        }

        typename ClientType::SharedPtr client;
    };

    std::weak_ptr<rclcpp::Node> node;
    std::stop_token stop;
    typename rclcpp::Client<SRV>::SharedPtr pClient;
};

// ---------------------------------------------------------------------------
// RosCommunicatorApp
// ---------------------------------------------------------------------------
class RosCommunicatorApp
{
public:
    explicit RosCommunicatorApp(std::stop_token shutdown = {}) : shutdown(shutdown) {}
    ~RosCommunicatorApp();

    STATUS Setup(int argc, char ** argv);

    STATUS Login(const std::string & id);
    STATUS Logout();

    template<typename MSG>
    STATUS CreatePublisher(const std::string & name)
    {
        if (!OnOwnerThread()) {return ERROR;}
        if (!pNode)
        {
            return UNINITIALIZED;
        }
        if (publishers.contains(name)) {return ERROR;}
        publishers[name] = std::make_shared<RosPublisher<MSG>>(
            pNode->create_publisher<MSG>(name, 10)
        );
        return OK;
    }

    template<typename MSG>
    std::shared_ptr<RosPublisher<MSG>> GetPublisher(const std::string & name)
    {
        if (!OnOwnerThread()) {return nullptr;}
        auto it = publishers.find(name);
        if (!pNode || it == publishers.end()) {return nullptr;}
        const auto * handle = std::any_cast<std::shared_ptr<RosPublisher<MSG>>>(&it->second);
        return handle ? *handle : nullptr;
    }

    template<typename MSG>
    STATUS CreateSubscriber(const std::string & name, Callback<MSG> cb)
    {
        if (!OnOwnerThread()) {return ERROR;}
        if (!pNode) {return UNINITIALIZED;}
        subscribers[name] = pNode->create_subscription<MSG>(
            name, 10,
            [cb](const MSG & msg) {cb(msg);});
        return OK;
    }

    STATUS DeletePublisher(const std::string & name);
    STATUS DeleteSubscriber(const std::string & name);

    template<ServiceInterface SRV>
    STATUS CreateClient(const std::string & name)
    {
        if (!OnOwnerThread()) {return ERROR;}
        if (!pNode) {return UNINITIALIZED;}
        if (clients.contains(name)) {return ERROR;}
        ClientEntry entry;
        entry.handle = std::make_shared<RosClient<SRV>>(
            pNode->create_client<SRV>(name), pNode, entry.stop.get_token());
        entry.onShutdown = std::make_unique<ClientEntry::Callback>(shutdown,
            [source = entry.stop]() mutable {source.request_stop();});
        clients.emplace(name, std::move(entry));
        return OK;
    }

    template<ServiceInterface SRV>
    std::shared_ptr<RosClient<SRV>> GetClient(const std::string & name)
    {
        if (!OnOwnerThread()) {return nullptr;}
        auto it = clients.find(name);
        if (!pNode || it == clients.end()) {return nullptr;}
        const auto * handle = std::any_cast<std::shared_ptr<RosClient<SRV>>>(&it->second.handle);
        return handle ? *handle : nullptr;
    }

    template<ServiceInterface SRV>
    STATUS CreateService(
        const std::string & name,
        ResponderCallback<typename SRV::Request, typename SRV::Response> rcb)
    {
        if (!OnOwnerThread()) {return ERROR;}
        if (!pNode) {return UNINITIALIZED;}
        services[name] = pNode->create_service<SRV>(
            name,
            [rcb](typename SRV::Request::SharedPtr req,
            typename SRV::Response::SharedPtr res)
            {*res = rcb(*req);});
        return OK;
    }

    STATUS DeleteClient(const std::string & name);
    STATUS DeleterService(const std::string & name);

private:
    // Singleton that reference-counts rclcpp::init / rclcpp::shutdown across all
    // RosCommunicatorApp instances. First acquire() calls init; last release() calls
    // shutdown. Safe to create and destroy multiple apps in any order.
    class RclcppHandle
    {
public:
        static void acquire(int argc, char ** argv);
        static void release();
        RclcppHandle() = delete;
    };

    bool OnOwnerThread() const noexcept
    {
        return std::this_thread::get_id() == ownerThread;
    }

    void StopSession();
    const std::thread::id ownerThread{std::this_thread::get_id()};
    std::stop_token shutdown;
    struct StopExecutor
    {
        rclcpp::Executor * executor;
        void operator()() const {executor->cancel();}
    };
    std::optional<std::stop_callback<StopExecutor>> executorStop;
    bool setupCalled{false};

    std::future<void> spinWorker;

    rclcpp::Node::SharedPtr pNode;
    std::unique_ptr<rclcpp::executors::MultiThreadedExecutor> pExecutor;
    rclcpp::CallbackGroup::SharedPtr sharedGroup;
    rclcpp::CallbackGroup::SharedPtr clientGroup;

    // Type-erased storage — publishers hold RosPublisher<MSG>, clients hold RosClient<SRV>.
    std::unordered_map<std::string, std::any> publishers;
    std::unordered_map<std::string, rclcpp::SubscriptionBase::SharedPtr> subscribers;
    struct ClientEntry
    {
        std::any handle;
        std::stop_source stop;
        using Callback = std::stop_callback<std::function<void()>>;
        std::unique_ptr<Callback> onShutdown;
    };
    std::unordered_map<std::string, ClientEntry> clients;
    std::unordered_map<std::string, rclcpp::ServiceBase::SharedPtr> services;
};

// Verify RosCommunicatorApp satisfies the app concepts.
static_assert(MessengerApp<RosCommunicatorApp>);
static_assert(CommunicatorApp<RosCommunicatorApp>);
} // namespace HitchHike::Communication
