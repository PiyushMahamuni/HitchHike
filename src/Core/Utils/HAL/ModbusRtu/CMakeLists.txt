cmake_minimum_required(VERSION 3.22)
project(ModbusRtu LANGUAGES CXX)

add_library(ModbusRtu src/ModbusRtu.cpp)
target_compile_features(ModbusRtu PUBLIC cxx_std_20)
target_include_directories(ModbusRtu PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
install(TARGETS ModbusRtu EXPORT ModbusRtuTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT ModbusRtuTargets FILE ModbusRtuConfig.cmake DESTINATION lib/cmake/ModbusRtu)

