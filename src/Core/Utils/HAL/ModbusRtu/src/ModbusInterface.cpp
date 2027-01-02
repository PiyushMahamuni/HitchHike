#include <ModbusRtu/ModbusInterface.hpp>
#include <communication/Communicator.hpp>
#include <motor_interfaces/srv/exchange_rtu.hpp>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace HitchHike::HAL
{
    namespace
    {
        using namespace Communication;
        using Diagnostics::OK;
        using ExchangeRtu = motor_interfaces::srv::ExchangeRtu;
        using namespace std::chrono_literals;
        using Bridge = ModbusInterfaceRosSimulation;

        std::string ServiceName(unsigned bus)
        {
            return "/HAL/Serial" + std::to_string(bus) + "/exchange_rtu";
        }

        template<typename Configure>
        void InstallBridge(Communicator& comm, int argc, char** argv, const char* nodeName,
                           Configure configure)
        {
            if (comm.GetCommunicatorApp<RosCommunicatorApp>(Bridge::BridgeAppName) ||
                comm.InstallCommunicatorApp<RosCommunicatorApp>(Bridge::BridgeAppName) != OK)
            {
                throw std::runtime_error("Could not install HAL_Simulation_Bridge");
            }
            try
            {
                RosCommunicatorApp* app = comm.GetCommunicatorApp<RosCommunicatorApp>(Bridge::BridgeAppName);
                if (!app || app->Setup(argc, argv) != OK || app->Login(nodeName) != OK)
                {
                    throw std::runtime_error("Could not start HAL_Simulation_Bridge");
                }
                configure(*app);
            }
            catch (...)
            {
                comm.UninstallApp(Bridge::BridgeAppName);
                throw;
            }
        }
    }

    struct ModbusInterfaceRosSimulation::Client
    {
        std::shared_ptr<Communication::RosClient<ExchangeRtu>> channel;
    };

    ModbusInterfaceRosSimulation::ModbusInterfaceRosSimulation(
        Communication::Communicator& comm, int argc, char** argv, unsigned bus)
        : client(std::make_shared<Client>())
    {
        const std::string service = ServiceName(bus);
        InstallBridge(comm, argc, argv, "hal_simulation_bridge_client", [&](Communication::RosCommunicatorApp& app)
        {
            if (app.CreateClient<ExchangeRtu>(service) != OK)
            {
                throw std::runtime_error("Could not create RTU client at " + service);
            }
            client->channel = app.GetClient<ExchangeRtu>(service);
            if (!client->channel || !client->channel->WaitForService(5s))
            {
                throw std::runtime_error("RTU service unavailable at " + service);
            }
        });
    }

    void ModbusInterfaceRosSimulation::Serve(
        Communication::Communicator& comm, int argc, char** argv, unsigned bus, FrameResponder responder)
    {
        if (!responder)
        {
            throw std::invalid_argument("Missing RTU responder");
        }
        const std::string service = ServiceName(bus);
        InstallBridge(comm, argc, argv, "hal_simulation_bridge_server", [&](Communication::RosCommunicatorApp& app)
        {
            if (app.CreateService<ExchangeRtu>(service, [handler = std::move(responder)](const ExchangeRtu::Request& request)
            {
                const Frame reply = handler(request.request_frame);
                ExchangeRtu::Response response;
                response.response_frame.assign(reply.begin(), reply.end());
                return response;
            }) != OK)
            {
                throw std::runtime_error("Could not serve RTU at " + service);
            }
        });
    }

    Frame ModbusInterfaceRosSimulation::Exchange(std::span<const std::uint8_t> frame) const
    {
        ExchangeRtu::Request request;
        request.request_frame.assign(frame.begin(), frame.end());
        const std::optional<ExchangeRtu::Response> response = client->channel->Request(request, 1s);
        if (!response)
        {
            return {};
        }
        return {response->response_frame.begin(), response->response_frame.end()};
    }

    ModbusInterfaceInMemory::ModbusInterfaceInMemory(FrameResponder responder)
        : responder(std::move(responder))
    {
        if (!this->responder)
        {
            throw std::invalid_argument("Missing RTU responder");
        }
    }

    Frame ModbusInterfaceInMemory::Exchange(std::span<const std::uint8_t> frame) const
    {
        return responder(frame);
    }

    ModbusInterface::ModbusInterface(ModbusInterface_VT transport) : transport(std::move(transport))
    {
    }

    Frame ModbusInterface::Exchange(std::span<const std::uint8_t> frame) const
    {
        return std::visit([frame](const auto& backend) { return backend.Exchange(frame); }, transport);
    }
}
