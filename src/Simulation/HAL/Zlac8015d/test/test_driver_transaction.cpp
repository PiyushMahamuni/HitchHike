#include <zlac8015d/ModbusResponder.hpp>
#include <zlac8015d/ZLAC8015DDriver.hpp>
#include <gtest/gtest.h>

namespace
{
using namespace HitchHike;
using Status = HAL::ModbusRtuClient::Status;

TEST(DriverTransaction, SelectsVelocityModeUsingManualFrame)
{
    Simulation::ZLAC8015DEmulator device{1024};
    HAL::Frame expected{1, 6, 0x20, 0x0d, 0, 3, 0x53, 0xc8};
    HAL::ModbusRtuClient client([&](auto request) {
        EXPECT_EQ(HAL::Frame(request.begin(), request.end()), expected);
        return Simulation::RespondToRequest(device, 1, request);
    });
    HAL::ZLAC8015DDriver driver(client, 1);
    auto corrupt = expected;
    corrupt.back() ^= 1;
    EXPECT_TRUE(Simulation::RespondToRequest(device, 1, corrupt).empty());
    EXPECT_TRUE(Simulation::RespondToRequest(device, 2, expected).empty());
    std::array<std::uint16_t, 1> mode{};
    ASSERT_EQ(device.Read(0x200d, mode, {}), Simulation::ZLAC8015DEmulator::Result::Ok);
    EXPECT_EQ(mode[0], 0);
    ASSERT_EQ(driver.SelectVelocityMode().status, Status::Ok);
    ASSERT_EQ(device.Read(0x200d, mode, {}), Simulation::ZLAC8015DEmulator::Result::Ok);
    EXPECT_EQ(mode[0], 3);
}

TEST(DriverTransaction, DistinguishesDeviceRejectionSilenceAndBadAcknowledgement)
{
    Simulation::ZLAC8015DEmulator device{1024};
    HAL::ModbusRtuClient client([&](auto request) {
        return Simulation::RespondToRequest(device, 1, request);
    });
    auto result = client.WriteSingle(1, 0xffff, 1);
    EXPECT_EQ(result.status, Status::DeviceException);
    EXPECT_EQ(result.exceptionCode, 2);
    EXPECT_EQ(client.WriteSingle(2, 0x200d, 3).status, Status::NoReply);
    HAL::ModbusRtuClient wrongEcho([](auto) {
        HAL::Frame reply{1, 6, 0x20, 0x0e, 0, 3};
        HAL::AppendCrc(reply);
        return reply;
    });
    EXPECT_EQ(wrongEcho.WriteSingle(1, 0x200d, 3).status, Status::InvalidReply);
}
}
