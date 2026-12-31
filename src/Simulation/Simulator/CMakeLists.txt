cmake_minimum_required(VERSION 3.22)
project(Simulator)

find_package(Entities REQUIRED)
find_package(Diagnostics REQUIRED)
add_library(Native2D src/Native2D.cpp src/Simulator.cpp)
target_link_libraries(Native2D PUBLIC Entities)
target_compile_features(Native2D PUBLIC cxx_std_20)
target_include_directories(Native2D PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_include_directories(Native2D SYSTEM PUBLIC "$<BUILD_INTERFACE:${Diagnostics_INCLUDE_DIRS}>")
install(TARGETS Native2D EXPORT Native2DTargets)
install(DIRECTORY include/Simulator DESTINATION include)
install(EXPORT Native2DTargets DESTINATION lib/cmake/Native2D)
install(FILES Native2DConfig.cmake DESTINATION lib/cmake/Native2D)

option(BUILD_SIMULATOR_VIEWER "Build the existing Raylib viewer" ON)
if(NOT BUILD_SIMULATOR_VIEWER)
    return()
endif()

# Find raylib
find_package(raylib REQUIRED)

# Add geometry library
find_package(Geometry REQUIRED)

set(SOURCES
        src/world.cpp
)

# Interface library for compile flags
add_library(HitchHike_INTERFACE_SIM INTERFACE)

target_compile_options(HitchHike_INTERFACE_SIM 
        INTERFACE
                -Wall
                -Wextra
                -Wpedantic
                -Werror
)

add_library(${PROJECT_NAME} ${SOURCES})


target_include_directories(${PROJECT_NAME}
        PUBLIC
                ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME}
        PUBLIC
                HitchHike_INTERFACE_SIM
                Entities
                raylib
                Geometry::Geometry
)


add_executable(abcd main.cpp)
target_link_libraries(abcd PRIVATE Simulator)

install(TARGETS ${PROJECT_NAME} abcd
    DESTINATION lib/${PROJECT_NAME}
)
