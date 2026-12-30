#pragma once

#include <diagnostics/Status.hpp>
#include <memory>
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
using Result = std::variant<Pending, Completed<T>, TimedOut, Failed, Cancelled>;
} // namespace Request

template<typename T>
class RequestHandle
{
public:
    struct Operation
    {
        virtual ~Operation() = default;
        virtual Request::Result<T> Poll() = 0;
        virtual Diagnostics::STATUS Cancel() noexcept = 0;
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
        if (!operation) {return Request::Cancelled{};}
        return operation->Poll();
    }

    Diagnostics::STATUS Cancel() noexcept
    {
        return operation ? operation->Cancel() : Diagnostics::ERROR;
    }

private:
    std::shared_ptr<Operation> operation;
};
} // namespace HitchHike::Communication
