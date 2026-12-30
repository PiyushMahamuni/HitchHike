cmake_minimum_required(VERSION 3.22)
project(Zlac8015dDriver LANGUAGES CXX)

find_package(ModbusRtu REQUIRED)

add_library(Zlac8015dDriver src/ZLAC8015DDriver.cpp)
target_link_libraries(Zlac8015dDriver PUBLIC ModbusRtu)
target_compile_features(Zlac8015dDriver PUBLIC cxx_std_20)
target_include_directories(Zlac8015dDriver PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
install(TARGETS Zlac8015dDriver EXPORT Zlac8015dDriverTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT Zlac8015dDriverTargets FILE Zlac8015dDriverTargets.cmake DESTINATION lib/cmake/Zlac8015dDriver)
install(FILES Zlac8015dDriverConfig.cmake DESTINATION lib/cmake/Zlac8015dDriver)

