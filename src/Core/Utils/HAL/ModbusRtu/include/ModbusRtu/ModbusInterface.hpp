#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <variant>
#include <vector>

namespace HitchHike::Communication
{
    class Communicator;
}

namespace HitchHike::HAL
{
    using Frame = std::vector<std::uint8_t>;
    using FrameResponder = std::function<Frame(std::span<const std::uint8_t>)>;

    class ModbusInterfaceRosSimulation
    {
    public:
        inline static constexpr char BridgeAppName[] = "HAL_Simulation_Bridge";

        // The Communicator owns the bridge app and must outlive the transport.
        ModbusInterfaceRosSimulation(Communication::Communicator& comm, int argc, char** argv, unsigned bus);
        static void Serve(Communication::Communicator& comm, int argc, char** argv, unsigned bus,
                          FrameResponder responder);
        Frame Exchange(std::span<const std::uint8_t> frame) const;

    private:
        struct Client;
        std::shared_ptr<Client> client;
    };

    // Allows protocol tests to exchange frames without launching ROS.
    class ModbusInterfaceInMemory
    {
    public:
        explicit ModbusInterfaceInMemory(FrameResponder responder);
        Frame Exchange(std::span<const std::uint8_t> frame) const;

    private:
        FrameResponder responder;
    };

    using ModbusInterface_VT = std::variant<ModbusInterfaceRosSimulation, ModbusInterfaceInMemory>;

    class ModbusInterface
    {
    public:
        explicit ModbusInterface(ModbusInterface_VT transport);
        // An empty response denotes no reply.
        Frame Exchange(std::span<const std::uint8_t> frame) const;

    private:
        ModbusInterface_VT transport;
    };
}
