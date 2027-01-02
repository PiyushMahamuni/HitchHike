#include <communication/Communicator.hpp>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <mutex>
#include <system_error>
#include <thread>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

namespace
{
    std::mutex registrationMutex;
    unsigned int registrations = 0;
    struct sigaction previousInterrupt {};
    struct sigaction previousTerminate {};
    std::atomic<bool> running{true};
    static_assert(std::atomic<bool>::is_always_lock_free);

    std::stop_source activeSource{std::nostopstate};
    std::atomic<int> wakeFd{-1};
    static_assert(std::atomic<int>::is_always_lock_free);

    void WakeDispatcher() noexcept
    {
        const std::uint64_t one = 1;
        const int fd = wakeFd.load(std::memory_order_relaxed);
        while (::write(fd, &one, sizeof(one)) < 0 && errno == EINTR)
        {
        }
        // EAGAIN means a wakeup is already pending.
    }

    void RequestShutdown(int) noexcept
    {
        const int savedErrno = errno;
        running.store(false, std::memory_order_relaxed);
        WakeDispatcher();
        errno = savedErrno;
    }

    // One wake descriptor for the process lifetime: an in-flight signal handler
    // cannot accidentally write to a descriptor reused by a later registration.
    class SignalDispatcher
    {
    public:
        SignalDispatcher()
        {
            const int fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
            if (fd < 0)
            {
                throw std::system_error(errno, std::generic_category(), "create signal eventfd");
            }
            wakeFd.store(fd);
            try
            {
                worker = std::jthread([fd](std::stop_token stop) {
                    struct pollfd wake{fd, POLLIN, 0};
                    while (!stop.stop_requested())
                    {
                        if (::poll(&wake, 1, -1) < 0 && errno == EINTR)
                        {
                            continue;
                        }
                        std::uint64_t count;
                        if (::read(fd, &count, sizeof(count)) != sizeof(count))
                        {
                            continue;
                        }
                        std::stop_source source{std::nostopstate};
                        {
                            std::lock_guard<std::mutex> lock(registrationMutex);
                            if (!running.load())
                            {
                                source = activeSource;
                            }
                        }
                        source.request_stop();
                    }
                });
            }
            catch (...)
            {
                ::close(wakeFd.exchange(-1));
                throw;
            }
        }

        ~SignalDispatcher()
        {
            worker.request_stop();
            WakeDispatcher();
            worker.join();
            ::close(wakeFd.exchange(-1));
        }

    private:
        std::jthread worker;
    };
}

namespace HitchHike::Communication
{
    Communicator::SignalRegistration::SignalRegistration()
    {
        std::lock_guard<std::mutex> lock(registrationMutex);
        if (registrations == 0)
        {
            static SignalDispatcher dispatcher;
            activeSource = std::stop_source{};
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
        source = activeSource;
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
