cmake_minimum_required(VERSION 3.22)
project(simulation_interfaces)

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)
rosidl_generate_interfaces(${PROJECT_NAME} "msg/RobotSnapshot.msg")
ament_export_dependencies(rosidl_default_runtime)
ament_package()
