cmake_minimum_required(VERSION 3.22)
project(Entities LANGUAGES CXX)

find_package(Geometry REQUIRED)
add_library(Entities src/DifferentialDriveRobot.cpp src/entity.cpp src/obstacle.cpp src/robot.cpp)
target_compile_features(Entities PUBLIC cxx_std_20)
target_link_libraries(Entities PUBLIC Geometry::Geometry)
target_include_directories(Entities PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
install(TARGETS Entities EXPORT EntitiesTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT EntitiesTargets DESTINATION lib/cmake/Entities)
install(FILES EntitiesConfig.cmake DESTINATION lib/cmake/Entities)
