cmake_minimum_required(VERSION 3.8)
project(Communication)

# Enable additional compiler warnings for GCC/Clang
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Specify C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find ament and other dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(Diagnostics REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)

include_directories(include/)

set(SOURCES
    src/RosCommunicatorApp.cpp
    src/Communicator.cpp
)

add_library(${PROJECT_NAME} ${SOURCES})

ament_target_dependencies(${PROJECT_NAME}
    rclcpp
    Diagnostics
    std_srvs
    std_msgs
)

install(
    TARGETS
        ${PROJECT_NAME}
    EXPORT CommunicationTargets
    DESTINATION
        lib/${PROJECT_NAME}
)

# -------------------------------------------------------------------
# Standalone communication examples
# -------------------------------------------------------------------
foreach(app pub_app sub_app client_app async_client_app async_callback_client_app service_app)
    add_executable(${app} Examples/${app}.cpp)
    target_include_directories(${app} PRIVATE include/)
    ament_target_dependencies(${app} rclcpp std_msgs std_srvs Diagnostics)
    target_link_libraries(${app} ${PROJECT_NAME})
    install(TARGETS ${app} DESTINATION lib/${PROJECT_NAME})
endforeach()

if(BUILD_TESTING)
    find_package(ament_cmake_gtest REQUIRED)
    find_package(std_srvs REQUIRED)

    ament_add_gtest(test_concepts test/test_concepts.cpp)
    ament_add_gtest(test_ros_communicator_app test/test_ros_communicator_app.cpp)
    ament_add_gtest(test_communicator test/test_communicator.cpp)
    ament_add_gtest(test_shutdown_signals test/test_shutdown_signals.cpp)

    foreach(test_target test_concepts test_ros_communicator_app test_communicator test_shutdown_signals)
        target_include_directories(${test_target} PRIVATE include/)
        ament_target_dependencies(${test_target}
            rclcpp
            std_msgs
            std_srvs
            Diagnostics
        )
        target_link_libraries(${test_target} ${PROJECT_NAME})
    endforeach()
endif()

install(DIRECTORY include/ DESTINATION include)
ament_export_include_directories(include)
ament_export_targets(CommunicationTargets)
ament_export_dependencies(rclcpp Diagnostics std_msgs std_srvs)

ament_package()
