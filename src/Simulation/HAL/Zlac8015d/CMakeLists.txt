cmake_minimum_required(VERSION 3.22)
project(Zlac8015d LANGUAGES CXX)

find_package(ModbusRtu REQUIRED)
add_library(Zlac8015d src/ZLAC8015DEmulator.cpp src/ModbusResponder.cpp)
target_link_libraries(Zlac8015d PUBLIC ModbusRtu)
target_compile_features(Zlac8015d PUBLIC cxx_std_20)
target_include_directories(Zlac8015d PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
install(TARGETS Zlac8015d EXPORT Zlac8015dTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT Zlac8015dTargets FILE Zlac8015dTargets.cmake DESTINATION lib/cmake/Zlac8015d)
install(FILES Zlac8015dConfig.cmake DESTINATION lib/cmake/Zlac8015d)

include(CTest)
if(BUILD_TESTING)
    find_package(Zlac8015dDriver REQUIRED)
    find_package(GTest REQUIRED)
    add_executable(test_device test/test_device.cpp test/test_driver_transaction.cpp)
    target_link_libraries(test_device PRIVATE Zlac8015d Zlac8015dDriver GTest::gtest_main)
    add_test(NAME velocity_device COMMAND test_device)
endif()
