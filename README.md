# HitchHike
Standardizing AMR development.
Formalizing repeatedly used concepts in AMR development.
Building Utilities and pipelines used frequently in AMR development.
Using closed set polymorphism and concept contracts to establish design patterns for different classes / subsystesms and pipelines.

## Build and test

Use CMake 3.22+, a C++20 compiler, ROS 2 Jazzy with ament and ROS interface
generators, raylib, and tl-expected. Tests also require ament_cmake_gtest.
Run from the repository root in a fresh Bash shell.

```bash
source /opt/ros/jazzy/setup.bash
cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/cmake --parallel 4
ctest --test-dir build/cmake --output-on-failure
source build/cmake/install/setup.bash
ros2 run communication pub_app
```

The root project builds all nine packages and stages their installs under
`build/cmake/install`. Each package keeps its own CMake configuration for
ROS code generation and standalone builds. To iterate on one package, use
`cmake --build build/cmake --target communication` and
`ctest --test-dir build/cmake -R communication --output-on-failure`.

`bash Build.sh --test` wraps the same workflow. Omit `--test` to skip building
and running tests. Add `Debug` for debug symbols or `--clean` to remove
`build/cmake` before configuration.

Colcon is optional. For separate package discovery, use
`colcon build --base-paths src --cmake-args -DBUILD_TESTING=ON` followed by
`colcon test --base-paths src`. Use a fresh build directory or reconfigure
existing package builds to clear previously registered lint tests.
