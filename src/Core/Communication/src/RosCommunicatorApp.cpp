// ==========================================================================
// RosCommunicatorApp
// DESCRIPTION:
// AUTHOR: Piyush Mahamuni
// ==========================================================================

#include <communication/RosCommunicatorApp.hpp>
#include <rclcpp/rclcpp.hpp>
#include <mutex>

namespace
{
    std::mutex gRclcppMtx;
    int gRclcppRefCount = 0;
}

namespace HitchHike::Communication
{
    using namespace Diagnostics;

    void RosCommunicatorApp::RclcppHandle::acquire(int argc, char ** argv)
    {
        std::lock_guard<std::mutex> lock(gRclcppMtx);
        if (gRclcppRefCount == 0)
        {
            rclcpp::init(argc, argv, rclcpp::InitOptions{}, rclcpp::SignalHandlerOptions::None);
        }
        ++gRclcppRefCount;
    }

    void RosCommunicatorApp::RclcppHandle::release()
    {
        std::lock_guard<std::mutex> lock(gRclcppMtx);
        if (--gRclcppRefCount == 0)
        {
            rclcpp::shutdown();
        }
    }

    STATUS RosCommunicatorApp::Setup(int argc, char ** argv)
    {
        if (!OnOwnerThread()) {return ERROR;}
        if (!setupCalled)
        {
            try
            {
                RclcppHandle::acquire(argc, argv);
            }
            catch (const std::exception &)
            {
                return ERROR;
            }
            setupCalled = true;
        }
        return OK;
    }

    RosCommunicatorApp::~RosCommunicatorApp()
    {
        StopSession();
        if (setupCalled)
        {
            RclcppHandle::release();
        }
    }

    STATUS RosCommunicatorApp::Login(const std::string & id)
    {
        if (!OnOwnerThread()) {return ERROR;}
        if (!setupCalled) {return UNINITIALIZED;}
        if (pNode) {return ERROR;}

        try
        {
            auto node = std::make_shared<rclcpp::Node>(id);
            auto executor = std::make_unique<rclcpp::executors::MultiThreadedExecutor>();
            executor->add_node(node);
            auto worker = std::async(std::launch::async,
                [exec = executor.get()] {exec->spin();});

            // cancel() before spin() starts can be lost. Also detect an early
            // worker exit instead of waiting indefinitely for startup.
            while (!executor->is_spinning())
            {
                if (worker.wait_for(std::chrono::milliseconds(1)) == std::future_status::ready)
                {
                    return ERROR;
                }
            }

            pNode = std::move(node);
            pExecutor = std::move(executor);
            spinWorker = std::move(worker);
            executorStop.emplace(shutdown, StopExecutor{pExecutor.get()});
        }
        catch (const std::exception &)
        {
            return ERROR;
        }
        return OK;
    }

    STATUS RosCommunicatorApp::Logout()
    {
        if (!OnOwnerThread()) {return ERROR;}
        StopSession();
        return OK;
    }

    void RosCommunicatorApp::StopSession()
    {
        if (!pNode)
        {
            return;
        }

        for (auto & [name, entry] : clients)
        {
            entry.stop.request_stop();
        }

        executorStop.reset();
        pExecutor->cancel();
        spinWorker.wait();
        spinWorker = {};

        publishers.clear();
        subscribers.clear();
        clients.clear();
        services.clear();

        pExecutor->remove_node(pNode);
        pExecutor.reset();
        pNode.reset();
    }

    STATUS RosCommunicatorApp::DeletePublisher(const std::string & name)
    {
        if (!OnOwnerThread()) {return ERROR;}
        return publishers.erase(name) ? OK : ERROR;
    }

    STATUS RosCommunicatorApp::DeleteSubscriber(const std::string & name)
    {
        if (!OnOwnerThread()) {return ERROR;}
        return subscribers.erase(name) ? OK : ERROR;
    }

    STATUS RosCommunicatorApp::DeleteClient(const std::string & name)
    {
        if (!OnOwnerThread()) {return ERROR;}
        auto it = clients.find(name);
        if (it == clients.end()) {return ERROR;}
        it->second.stop.request_stop();
        clients.erase(it);
        return OK;
    }

    STATUS RosCommunicatorApp::DeleterService(const std::string & name)
    {
        if (!OnOwnerThread()) {return ERROR;}
        return services.erase(name) ? OK : ERROR;
    }
}
