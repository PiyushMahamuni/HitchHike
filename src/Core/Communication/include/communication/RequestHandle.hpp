#pragma once

#include <diagnostics/Status.hpp>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <utility>
#include <variant>

namespace HitchHike::Communication
{
namespace Request
{
    struct Pending {};

    template<typename T>
    struct Completed
    {
        T response;
    };

    struct TimedOut {};
    struct Failed
    {
        Diagnostics::STATUS reason;
    };
    struct Cancelled {};

    template<typename T>
    using Result_VT = std::variant<Pending, Completed<T>, TimedOut, Failed, Cancelled>;
} // namespace Request

template<typename T>
class RequestHandle
{
public:
    class Operation : public std::enable_shared_from_this<Operation>
    {
    public:
        virtual ~Operation() = default;

        Request::Result_VT<T> Poll()
        {
            std::lock_guard<std::mutex> lock(mutex);
            CheckDeadline();
            return result;
        }

        Diagnostics::STATUS Cancel() noexcept
        {
            std::lock_guard<std::mutex> lock(mutex);
            CheckDeadline();
            if (!Pending())
            {
                return Diagnostics::ERROR;
            }
            Finish(Request::Cancelled{});
            return Diagnostics::OK;
        }

    protected:
        using Clock = std::chrono::steady_clock;

        // Called once by the adapter, after the operation has shared ownership.
        // send and schedule register asynchronous callbacks; neither may invoke
        // its callback inline while registration holds the operation lock.
        template<typename Send, typename Schedule>
        void StartRequest(std::stop_token stop, bool available,
            std::chrono::nanoseconds timeout, Send send, Schedule schedule)
        {
            const std::weak_ptr<Operation> weak = this->weak_from_this();
            onStop.emplace(stop, [weak] {
                if (std::shared_ptr<Operation> self = weak.lock())
                {
                    self->Cancel();
                }
            });
            std::lock_guard<std::mutex> lock(mutex);
            if (!Pending())
            {
                return;
            }
            if (!available || stop.stop_requested())
            {
                Finish(Request::Cancelled{});
                return;
            }
            if (timeout <= std::chrono::nanoseconds::zero())
            {
                Finish(Request::TimedOut{});
                return;
            }

            const Clock::time_point now = Clock::now();
            deadline = now + std::min(timeout, Clock::time_point::max() - now);
            try
            {
                id = send();
                const Clock::duration remaining = deadline - Clock::now();
                if (remaining <= Clock::duration::zero())
                {
                    Finish(Request::TimedOut{});
                    return;
                }
                timer = schedule(remaining, [weak] {
                    if (std::shared_ptr<Operation> self = weak.lock())
                    {
                        self->Expire();
                    }
                });
            }
            catch (const std::exception &)
            {
                Finish(Request::Failed{Diagnostics::COMM_FAIL});
            }
        }

        template<typename ReadResponse>
        void Respond(ReadResponse readResponse)
        {
            std::lock_guard<std::mutex> lock(mutex);
            CheckDeadline();
            if (!Pending())
            {
                return;
            }
            try
            {
                Finish(Request::Completed<T>{readResponse()});
            }
            catch (const std::exception &)
            {
                Finish(Request::Failed{Diagnostics::COMM_FAIL});
            }
        }

        // Runs once under the operation lock; do not re-enter the handle.
        virtual void OnFinish(std::optional<std::int64_t> requestId) noexcept = 0;

    private:
        bool Pending() const {return std::holds_alternative<Request::Pending>(result);}

        void Expire()
        {
            std::lock_guard<std::mutex> lock(mutex);
            CheckDeadline();
        }

        void CheckDeadline()
        {
            if (Pending() && Clock::now() >= deadline)
            {
                Finish(Request::TimedOut{});
            }
        }

        void Finish(Request::Result_VT<T> terminal)
        {
            result = std::move(terminal);
            timer.reset();
            OnFinish(id);
        }

        std::mutex mutex;
        Request::Result_VT<T> result;
        Clock::time_point deadline = Clock::time_point::max();
        std::optional<std::int64_t> id;
        // Keeps the adapter's scheduled timer alive until the terminal transition.
        std::shared_ptr<void> timer;
        std::optional<std::stop_callback<std::function<void()>>> onStop;
    };

    explicit RequestHandle(std::shared_ptr<Operation> operation)
    : operation(std::move(operation)) {}

    RequestHandle(RequestHandle &&) noexcept = default;
    RequestHandle & operator=(RequestHandle && other) noexcept
    {
        if (this != &other)
        {
            Cancel();
            operation = std::move(other.operation);
        }
        return *this;
    }

    ~RequestHandle() {Cancel();}

    Request::Result_VT<T> Poll() const
    {
        if (!operation)
        {
            return Request::Cancelled{};
        }
        return operation->Poll();
    }

    bool IsPending() const
    {
        if (!operation)
        {
            return false;
        }
        return std::holds_alternative<Request::Pending>(operation->Poll());
    }

    bool IsCompleted() const
    {
        if (!operation)
        {
            return false;
        }
        return std::holds_alternative<Request::Completed<T>>(operation->Poll());
    }

    bool IsTimedOut() const
    {
        if (!operation)
        {
            return false;
        }
        return std::holds_alternative<Request::TimedOut>(operation->Poll());
    }

    bool IsFailed() const
    {
        if (!operation)
        {
            return false;
        }
        return std::holds_alternative<Request::Failed>(operation->Poll());
    }

    bool IsCancelled() const
    {
        if (!operation)
        {
            return true;
        }
        return std::holds_alternative<Request::Cancelled>(operation->Poll());
    }

    Diagnostics::STATUS Cancel() noexcept
    {
        return operation ? operation->Cancel() : Diagnostics::ERROR;
    }

private:
    std::shared_ptr<Operation> operation;
};
} // namespace HitchHike::Communication
