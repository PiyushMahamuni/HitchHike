cmake_minimum_required(VERSION 3.22)
project(simulation_demo LANGUAGES CXX)

find_package(ament_cmake REQUIRED)
find_package(Communication REQUIRED)
find_package(motor_interfaces REQUIRED)
find_package(Native2D REQUIRED)
find_package(Zlac8015d REQUIRED)
find_package(Zlac8015dDriver REQUIRED)

add_executable(simulator_node src/SimulatorNode.cpp)
ament_target_dependencies(simulator_node Communication motor_interfaces)
target_link_libraries(simulator_node Native2D Zlac8015d)

add_executable(driver_demo src/DriverDemo.cpp)
ament_target_dependencies(driver_demo Communication motor_interfaces)
target_link_libraries(driver_demo Zlac8015dDriver)

install(TARGETS simulator_node driver_demo DESTINATION lib/${PROJECT_NAME})
ament_package()
