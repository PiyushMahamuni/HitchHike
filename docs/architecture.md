# HitchHike architecture

HitchHike is a C++ workspace for autonomous mobile robots. It separates application messages, device protocols, and simulation state so that a controller need not know which simulator is running or whether a motor controller is physical. The most complete end-to-end example today is a host motor driver exchanging Modbus RTU frames with an emulated controller and a headless differential-drive robot. It runs in an integration test, not yet as a deployed ROS node graph.

## Package boundaries

| Location | Responsibility |
| --- | --- |
| [Core/Communication](../src/Core/Communication) and [Core/Interfaces](../src/Core/Interfaces) | Communication defines the application-facing messaging contracts and their ROS 2 implementation. Interfaces defines the motor, navigator, and localizer message/service packages. A message definition does not imply a running controller. |
| [Core/Controllers](../src/Core/Controllers) and [Core/Manager](../src/Core/Manager) | Intended home for controller logic and orchestration. The Localizer executable currently initializes ROS; the root build has no standalone Manager or Navigator target. |
| [Core/Diagnostics](../src/Core/Diagnostics), [Core/Storage](../src/Core/Storage), and [Core/Geometry](../src/Core/Geometry) | Shared status/diagnostic reporting, file I/O, and geometric primitives respectively. Geometry is reused by the simulation entity layer. |
| [Core/Utils/HAL/ModbusRtu](../src/Core/Utils/HAL/ModbusRtu) and [HAL/Zlac8015d](../src/HAL/Zlac8015d) | Shared RTU framing and client transactions live in Core. The host driver maps motor operations to device-specific register transactions. Neither needs to own a simulated world. |
| [Simulation/Entities](../src/Simulation/Entities) and [Simulation/Simulator](../src/Simulation/Simulator) | Entities defines spawn specifications, robot handles, and the differential-drive model. Simulator owns the world, spawned robots, and simulation time. The viewer is separate from headless stepping. |
| [Simulation/HAL/Zlac8015d](../src/Simulation/HAL/Zlac8015d) | Device-side RTU responder, register emulator, and adapter between wheel commands and the simulated robot. On hardware, controller firmware serves the responder role. |

## Application communication

Application code uses C++20 capability contracts for publishing, subscribing, and requesting or serving responses. The communicator selects among registered app types; ROS 2 is the implemented transport. Payloads at **this boundary** are ROS interface types. Modbus frames at the device boundary below are bytes, not ROS messages.

The ROS app's construction thread owns setup, login/logout, and channel registration and removal. Callbacks run on the executor; they must not tear down their own session. An asynchronous request returns a handle that can be polled or cancelled. See the [communication architecture](../src/Core/Communication/arch.md) for lifecycle, ownership, and request-result contracts.

## Motor command and feedback path

The host-side path is the same by design for hardware and simulation. The substitution point is the RTU client's frame-exchange callback, **not** the motor driver. The [driver transaction test](../src/Simulation/HAL/Zlac8015d/test/test_driver_transaction.cpp) exercises the following path in memory:

1. The host driver selects velocity mode, enables the controller, and sends paired wheel targets. The RTU client frames the register requests. The responder handles read holding registers (03), write single register (06), and write multiple registers (10 hexadecimal).
2. The emulator validates writes before changing device state. It starts disabled with no mode selected; stopping clears the targets, so enabling again does not resume an old command. It owns registers and command state, **not** measured wheel motion.
3. Before each world step, the world owner calls each drive binding to apply its committed targets. The binding converts RPM to radians per second. The owner then steps the world **once**, not once per robot. Native2D currently tracks the requested wheel velocities ideally; it does not simulate acceleration or braking ramps.
4. A feedback read samples wheel velocity and position from one robot snapshot and returns the corresponding speed or encoder registers. Reading does not advance time. The [simulation interface](../src/Simulation/Simulator/include/Simulator/SimulationInterface.hpp) is single-threaded; spawned handles are borrowed from the world and must not outlive it.

Native2D is the implemented backend. Physical RS485 and a ROS 2 simulated-serial transport are planned ways to carry the same frames; neither is required by the in-memory test or implemented by it. Gazebo and Isaac Sim are potential backends, not current implementations of the simulation interface.

## Build and verification

The [root CMake project](../CMakeLists.txt) builds packages as separate projects in dependency order and stages them into a shared install prefix. This preserves each ament package's metadata and ROS interface generation without requiring colcon to coordinate the workspace. Workspace targets use PascalCase; the ROS interface packages retain lowercase identifiers for rosidl.

[Build.sh](../Build.sh) builds Release by default. With ROS 2 Jazzy sourced, `bash Build.sh Debug --test` enables the package tests and runs them after a successful build. The build report distinguishes packages that failed from packages blocked by a dependency. The simulated HAL library depends on ModbusRtu and Entities; the host driver and Simulator are additional **test** dependencies, not runtime dependencies of the emulator.
