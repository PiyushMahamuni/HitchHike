#include <communication/Communicator.hpp>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <mutex>
#include <system_error>

namespace
{
    std::mutex registrationMutex;
    unsigned int registrations = 0;
    struct sigaction previousInterrupt {};
    struct sigaction previousTerminate {};
    std::atomic<bool> running{true};
    static_assert(std::atomic<bool>::is_always_lock_free);

    void RequestShutdown(int) noexcept
    {
        running.store(false, std::memory_order_relaxed);
    }
}

namespace HitchHike::Communication
{
    Communicator::SignalRegistration::SignalRegistration()
    {
        std::lock_guard<std::mutex> lock(registrationMutex);
        if (registrations == 0)
        {
            struct sigaction action {};
            action.sa_handler = RequestShutdown;
            sigemptyset(&action.sa_mask);
            running.store(true, std::memory_order_relaxed);
            if (sigaction(SIGINT, &action, &previousInterrupt) != 0)
            {
                throw std::system_error(errno, std::generic_category(), "install SIGINT handler");
            }
            if (sigaction(SIGTERM, &action, &previousTerminate) != 0)
            {
                const int error = errno;
                sigaction(SIGINT, &previousInterrupt, nullptr);
                throw std::system_error(error, std::generic_category(), "install SIGTERM handler");
            }
        }
        ++registrations;
    }

    Communicator::SignalRegistration::~SignalRegistration()
    {
        std::lock_guard<std::mutex> lock(registrationMutex);
        if (--registrations == 0)
        {
            sigaction(SIGTERM, &previousTerminate, nullptr);
            sigaction(SIGINT, &previousInterrupt, nullptr);
        }
    }

    bool Communicator::IsRunning() const noexcept
    {
        return running.load(std::memory_order_relaxed);
    }
}
