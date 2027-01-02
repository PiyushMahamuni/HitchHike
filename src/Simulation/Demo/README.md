# Cross-process simulation demo

Build the workspace with ROS 2 Jazzy sourced. In each terminal, source Jazzy
and then the workspace overlay (`source build/cmake/install/setup.bash`
from the repository root for the standard workspace build). Use the same ROS
domain and namespace in both terminals.

1. Simulator terminal: `ros2 run simulation_demo simulator_node`
2. Driver terminal: `ros2 run simulation_demo driver_demo`

The simulator prints the Native2D pose. The driver drives straight, turns in
place, and stops, printing wheel RPM and encoder counts from RTU feedback.
The driver exits nonzero if an exchange or speed check fails. Stop the
simulator with Ctrl+C.

Both processes use the Modbus ROS simulation backend, which installs the
Communicator app `HAL_Simulation_Bridge`. Bus 1 uses the service
`/HAL/Serial1/exchange_rtu` to carry complete RTU frames, including CRCs. It does not model
serial line timing. The demo is headless and does not use physical hardware.
