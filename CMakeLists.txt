cmake_minimum_required(VERSION 3.22)
project(HitchHike LANGUAGES NONE)

include(ExternalProject)
include(CTest)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Separate ament projects generate their own package metadata and install hooks.
set(stage "${CMAKE_BINARY_DIR}/install")
function(hitchhike_package name source)
  cmake_parse_arguments(PKG "TESTS" "" "DEPENDS" ${ARGN})
  set(binary "${CMAKE_BINARY_DIR}/packages/${name}")
  ExternalProject_Add(${name}
    SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/${source}"
    BINARY_DIR "${binary}"
    CMAKE_ARGS
      -DCMAKE_INSTALL_PREFIX:PATH=${stage}
      -DCMAKE_PREFIX_PATH:PATH=${stage}
      -DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}
      -DBUILD_TESTING:BOOL=${BUILD_TESTING}
    DEPENDS ${PKG_DEPENDS}
    BUILD_ALWAYS TRUE
  )
  if(BUILD_TESTING AND PKG_TESTS)
    add_test(NAME ${name} COMMAND "${CMAKE_CTEST_COMMAND}"
      --test-dir "${binary}" --output-on-failure --no-tests=error -C "$<CONFIG>")
  endif()
endfunction()

hitchhike_package(Geometry geometry)
hitchhike_package(Simulator simulator DEPENDS Geometry)
hitchhike_package(diagnostics diagnostics)
hitchhike_package(storage storage TESTS)
hitchhike_package(communication communication TESTS DEPENDS diagnostics)
hitchhike_package(motor_interfaces interfaces/HAL/motor_interfaces)
hitchhike_package(navigator_interfaces interfaces/Controllers/navigator_interfaces)
hitchhike_package(localizer_interfaces interfaces/Controllers/localizer_interfaces)
hitchhike_package(localizer localizer DEPENDS diagnostics localizer_interfaces)

# Load each installed ROS package's environment hooks after sourcing ROS.
file(WRITE "${stage}/setup.bash" [=[
for hitchhike_hook in "$(dirname "${BASH_SOURCE[0]}")"/share/*/local_setup.bash; do
  if [[ -f "$hitchhike_hook" ]]; then
    source "$hitchhike_hook"
  fi
done
unset hitchhike_hook
]=])
