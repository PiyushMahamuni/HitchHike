cmake_minimum_required(VERSION 3.8)
project(Localizer)

# Enable additional compiler warnings for GCC/Clang
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Specify C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find ament and other dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(Diagnostics REQUIRED)
find_package(localizer_interfaces REQUIRED)

include_directories(include/)

set(SOURCES
    src/main.cpp
)

add_executable(${PROJECT_NAME} ${SOURCES})

ament_target_dependencies(${PROJECT_NAME}
    rclcpp
    Diagnostics
    localizer_interfaces
)

install(
    TARGETS
        ${PROJECT_NAME}
    DESTINATION
        lib/${PROJECT_NAME}
)

# Export the runtime dependencies for the generated messages.
# ament_export_dependencies(rosidl_default_runtime)

ament_package()
