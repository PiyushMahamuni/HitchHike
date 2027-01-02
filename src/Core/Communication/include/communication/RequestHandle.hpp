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
template<typename T>
using ResponseCallback = std::function<void(const T &)>;

using TimeoutCallback = std::function<void()>;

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

    template<typename T>
    class Result
    {
    public:
        explicit Result(Result_VT<T> state = Pending{}) : state(std::move(state)) {}

        bool IsPending() const noexcept {return std::holds_alternative<Pending>(state);}
        bool IsCompleted() const noexcept {return std::holds_alternative<Completed<T>>(state);}
        bool IsTimedOut() const noexcept {return std::holds_alternative<TimedOut>(state);}
        bool IsFailed() const noexcept {return std::holds_alternative<Failed>(state);}
        bool IsCancelled() const noexcept {return std::holds_alternative<Cancelled>(state);}

        const T * GetResponse() const & noexcept
        {
            const Completed<T> * completed = std::get_if<Completed<T>>(&state);
            return completed ? &completed->response : nullptr;
        }
        const T * GetResponse() const && = delete;

        std::optional<Diagnostics::STATUS> GetFailureReason() const noexcept
        {
            if (const Failed * failed = std::get_if<Failed>(&state))
            {
                return failed->reason;
            }
            return std::nullopt;
        }

    private:
        Result_VT<T> state;
    };
} // namespace Request


template<typename T>
class RequestHandle
{
public:
    class Operation : public std::enable_shared_from_this<Operation>
    {
    public:
        virtual ~Operation() = default;

        Request::Result<T> Poll()
        {
            TransitionLock lock(*this);
            CheckDeadline();
            return result;
        }

        Diagnostics::STATUS Cancel() noexcept
        {
            TransitionLock lock(*this);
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

        explicit Operation(ResponseCallback<T> callback = {}, TimeoutCallback callbackOnTimeout = {})
        : callback(std::move(callback)), callbackOnTimeout(std::move(callbackOnTimeout)) {}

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
            TransitionLock lock(*this);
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
            TransitionLock lock(*this);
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
        // Notify on the thread that commits the result, after releasing the lock.
        class TransitionLock
        {
        public:
            explicit TransitionLock(Operation & operation)
            : operation(operation), lock(operation.mutex), wasPending(operation.Pending()) {}

            ~TransitionLock() noexcept
            {
                if (!wasPending || operation.Pending())
                {
                    return;
                }
                auto callback = std::move(operation.callback);
                auto callbackOnTimeout = std::move(operation.callbackOnTimeout);
                lock.unlock();
                try
                {
                    const Request::Result<T> & result = operation.result;
                    if (callback && result.IsCompleted())
                    {
                        callback(*result.GetResponse());
                    }
                    if (callbackOnTimeout && result.IsTimedOut())
                    {
                        callbackOnTimeout();
                    }
                }
                catch (...)
                {
                    // Callback exceptions cannot change the result or escape the executor.
                }
            }

        private:
            Operation & operation;
            std::unique_lock<std::mutex> lock;
            bool wasPending;
        };

        bool Pending() const {return result.IsPending();}

        void Expire()
        {
            TransitionLock lock(*this);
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
            result = Request::Result<T>(std::move(terminal));
            timer.reset();
            OnFinish(id);
        }

        std::mutex mutex;
        Request::Result<T> result;
        ResponseCallback<T> callback;
        TimeoutCallback callbackOnTimeout;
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

    Request::Result<T> Poll() const
    {
        const auto self = operation;
        if (!self)
        {
            return Request::Result<T>(Request::Cancelled{});
        }
        return self->Poll();
    }

    bool IsPending() const {return Poll().IsPending();}

    bool IsCompleted() const {return Poll().IsCompleted();}

    bool IsTimedOut() const {return Poll().IsTimedOut();}

    bool IsFailed() const {return Poll().IsFailed();}

    bool IsCancelled() const {return Poll().IsCancelled();}

    Diagnostics::STATUS Cancel() noexcept
    {
        const auto self = operation;
        return self ? self->Cancel() : Diagnostics::ERROR;
    }

private:
    std::shared_ptr<Operation> operation;
};
} // namespace HitchHike::Communication
