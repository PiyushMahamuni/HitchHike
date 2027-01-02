cmake_minimum_required(VERSION 3.22)
project(ModbusRtu LANGUAGES CXX)

find_package(Communication REQUIRED)
find_package(motor_interfaces REQUIRED)

add_library(ModbusRtu src/ModbusRtu.cpp src/ModbusInterface.cpp)
target_link_libraries(ModbusRtu PRIVATE
    Communication::Communication
    motor_interfaces::motor_interfaces__rosidl_generator_cpp
    motor_interfaces::motor_interfaces__rosidl_typesupport_cpp)
target_compile_features(ModbusRtu PUBLIC cxx_std_20)
target_include_directories(ModbusRtu PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
install(TARGETS ModbusRtu EXPORT ModbusRtuTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT ModbusRtuTargets DESTINATION lib/cmake/ModbusRtu)
install(FILES ModbusRtuConfig.cmake DESTINATION lib/cmake/ModbusRtu)

