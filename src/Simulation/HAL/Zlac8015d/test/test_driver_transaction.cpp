#include <zlac8015d/ModbusResponder.hpp>
#include <zlac8015d/SimulatedDrive.hpp>
#include <Simulator/Simulator.hpp>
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
    HAL::ModbusRtuClient client{HAL::ModbusInterface{HAL::ModbusInterfaceInMemory{[&](auto request) {
        EXPECT_EQ(HAL::Frame(request.begin(), request.end()), expected);
        return Simulation::RespondToRequest(device, 1, request);
    }}}};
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
    HAL::ModbusRtuClient client{HAL::ModbusInterface{HAL::ModbusInterfaceInMemory{[&](auto request) {
        return Simulation::RespondToRequest(device, 1, request);
    }}}};
    auto result = client.WriteSingle(1, 0xffff, 1);
    EXPECT_EQ(result.status, Status::DeviceException);
    EXPECT_EQ(result.exceptionCode, 2);
    EXPECT_EQ(client.WriteSingle(2, 0x200d, 3).status, Status::NoReply);
    HAL::ModbusRtuClient wrongEcho{HAL::ModbusInterface{HAL::ModbusInterfaceInMemory{[](auto) {
        HAL::Frame reply{1, 6, 0x20, 0x0e, 0, 3};
        HAL::AppendCrc(reply);
        return reply;
    }}}};
    EXPECT_EQ(wrongEcho.WriteSingle(1, 0x200d, 3).status, Status::InvalidReply);
}

TEST(DriverTransaction, Native2DFeedbackAdvancesOnlyOnTicks)
{
    using namespace Simulation;
    Simulator_VT backend = CreateSimulation(BackendKind::Native2D);
    SimulationInterface& world = *std::get<std::unique_ptr<Native2D>>(backend);
    EntityID robotId = 42;
    EXPECT_FALSE(world.GetEntityHandle(robotId));
    EXPECT_EQ(world.Spawn(DifferentialDriveSpec{0, 0.4}, robotId), Diagnostics::DATA_INVALID);
    EXPECT_EQ(robotId, 42);
    EntityID removedId{};
    ASSERT_EQ(world.Spawn(DifferentialDriveSpec{0.2, 0.4}, removedId), Diagnostics::OK);
    ASSERT_EQ(world.Spawn(DifferentialDriveSpec{0.2, 0.4}, robotId), Diagnostics::OK);
    const EntityHandleResult handle = world.GetEntityHandle(robotId);
    ASSERT_TRUE(handle);
    DifferentialDriveHandle& robot = std::get<std::reference_wrapper<DifferentialDriveHandle>>(*handle).get();
    EntityID otherId{};
    ASSERT_EQ(world.Spawn(DifferentialDriveSpec{0.2, 0.4}, otherId), Diagnostics::OK);
    EXPECT_NE(robotId, otherId);
    ASSERT_EQ(world.EraseEntity(removedId), Diagnostics::OK);
    EXPECT_EQ(world.EraseEntity(removedId), Diagnostics::DATA_INVALID);
    EXPECT_FALSE(world.GetEntityHandle(removedId));
    const EntityHandleResult survivingHandle = world.GetEntityHandle(robotId);
    ASSERT_TRUE(survivingHandle);
    EXPECT_EQ(&std::get<std::reference_wrapper<DifferentialDriveHandle>>(*survivingHandle).get(), &robot);
    EXPECT_TRUE(world.GetEntityHandle(otherId));
    EntityID replacementId{};
    ASSERT_EQ(world.Spawn(DifferentialDriveSpec{0.2, 0.4}, replacementId), Diagnostics::OK);
    EXPECT_NE(removedId, replacementId);
    EXPECT_FALSE(world.GetEntityHandle(removedId));
    EXPECT_EQ(world.Step(-1), Diagnostics::DATA_INVALID);
    ZLAC8015DEmulator device{1024};
    SimulatedDrive binding(device, robot);
    HAL::ModbusRtuClient client{HAL::ModbusInterface{HAL::ModbusInterfaceInMemory{[&](std::span<const std::uint8_t> frame) {
        return RespondToRequest(device, 1, frame, binding.Measurements());
    }}}};
    HAL::ZLAC8015DDriver driver(client, 1);
    ASSERT_EQ(driver.SelectVelocityMode().status, Status::Ok);
    ASSERT_EQ(driver.Enable().status, Status::Ok);
    ASSERT_EQ(driver.SetWheelSpeeds(60, 60).status, Status::Ok);
    EXPECT_EQ(driver.SetWheelSpeeds(0, 3001).status, Status::DeviceException);
    binding.ApplyCommands();
    ASSERT_EQ(world.Step(1), Diagnostics::OK);
    const double circumference_m = std::numbers::pi * 0.2;
    EXPECT_NEAR(robot.Snapshot().x_m, circumference_m, 1e-12);
    std::array<HAL::ZLAC8015DDriver::WheelFeedback, 2> feedback{};
    for (int read = 0; read < 2; ++read)
    {
        ASSERT_EQ(driver.ReadFeedback(feedback).status, Status::Ok);
        for (const HAL::ZLAC8015DDriver::WheelFeedback& wheel : feedback)
        {
            EXPECT_EQ(wheel.position_counts, 1024);
            EXPECT_EQ(wheel.velocity_rpm, 60);
        }
    }
    ASSERT_EQ(driver.SetWheelSpeeds(-60, 60).status, Status::Ok);
    binding.ApplyCommands();
    ASSERT_EQ(world.Step(2), Diagnostics::OK);
    EXPECT_NEAR(robot.Snapshot().x_m, circumference_m, 1e-12);
    EXPECT_NEAR(robot.Snapshot().y_m, 0, 1e-12);
    EXPECT_NEAR(robot.Snapshot().heading_rad, 2 * std::numbers::pi, 1e-12);
    ASSERT_EQ(driver.ReadFeedback(feedback).status, Status::Ok);
    EXPECT_EQ(feedback[0].position_counts, -1024);
    EXPECT_EQ(feedback[0].velocity_rpm, -60);
    EXPECT_EQ(feedback[1].position_counts, 3072);
    ASSERT_EQ(driver.Stop().status, Status::Ok);
    binding.ApplyCommands();
    ASSERT_EQ(world.Step(1), Diagnostics::OK);
    ASSERT_EQ(driver.ReadFeedback(feedback).status, Status::Ok);
    EXPECT_EQ(feedback[0].velocity_rpm, 0);
    EXPECT_EQ(feedback[1].velocity_rpm, 0);
    EXPECT_EQ(feedback[1].position_counts, 3072);
}
}
