# Drive the Native2D robot

Source ROS 2 Jazzy and build the workspace with `bash Build.sh Debug --test`
from the repository root. In **each** demo terminal, run:

```bash
source /opt/ros/jazzy/setup.bash
source build/cmake/install/setup.bash
```

Use the same ROS domain and namespace in all terminals, then start one
process per terminal:

| Order | Command | What it does |
| --- | --- | --- |
| 1 | `ros2 run simulation_demo simulator_node` | Runs the Modbus emulator and steps Native2D. |
| 2 | `ros2 run simulation_demo robot_controller` | Converts `cmd_vel` Twist messages to paired wheel RPM and sends them via the ZLAC8015D driver. |
| 3 (optional) | `ros2 run simulation_demo simulation_viewer` | Displays read-only pose, wheel speeds, and the trail. Requires Raylib and a display. |
| 4 | `ros2 run simulation_demo keyboard_teleop` | Publishes Twist commands from an interactive terminal. |

Hold **W/S** to drive forward/backward and **A/D** to turn left/right. Key
repeat sends fresh commands while held. **Space** requests a stop; **Q**
sends zero and exits teleop. The controller sends zero wheel targets after
500 ms without fresh input. Stop teleop before shutting down the other nodes.
The scripted `driver_demo` is an alternative to controller + teleop; don't run
both command sources on the same bus.

The controller uses Twist's `linear.x` (m/s) and `angular.z` (rad/s).
It preserves the wheel-speed ratio when limiting a command to the controller's
RPM range. Twist, the RTU service, and viewer telemetry all use HitchHike
Communicator. The actual driver builds Modbus RTU frames; the keyboard and
controller don't encode registers.

## Next: a local socket backend

The first alternative Communicator backend will use Unix-domain datagrams
for `cmd_vel` only. The controller binds a configured socket path and
teleop sends one Twist per datagram. Start with one sender and one receiver,
and select ROS or the socket backend at startup without changing the teleop
or motion logic. The Modbus RTU service and viewer telemetry stay on ROS.
Discovery, fan-out, and request/reply are out of scope for this first step.
