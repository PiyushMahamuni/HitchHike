cmake_minimum_required(VERSION 3.22)
project(HitchHike LANGUAGES NONE)

include(ExternalProject)
include(CTest)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Separate ament projects generate their own package metadata and install hooks.
set(stage "${CMAKE_BINARY_DIR}/install")
file(WRITE "${CMAKE_BINARY_DIR}/packages.tsv" "")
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
    string(JOIN " " dependencies ${PKG_DEPENDS})
    file(APPEND "${CMAKE_BINARY_DIR}/packages.tsv" "${name} ${dependencies}\n")
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_BINARY_DIR}/report-${name}.built"
        VERBATIM)

    if(BUILD_TESTING AND PKG_TESTS)
        add_test(NAME ${name} COMMAND "${CMAKE_CTEST_COMMAND}"
            --test-dir "${binary}" --output-on-failure --no-tests=error -C "$<CONFIG>")
    endif()
endfunction()

hitchhike_package(Diagnostics Core/Diagnostics)
hitchhike_package(Communication Core/Communication TESTS DEPENDS Diagnostics)
hitchhike_package(MotorInterfaces Core/Interfaces/HAL/MotorInterfaces)
hitchhike_package(ModbusRtu Core/Utils/HAL/ModbusRtu DEPENDS Communication MotorInterfaces)
hitchhike_package(Zlac8015dDriver HAL/Zlac8015d DEPENDS ModbusRtu)
set(zlac_test_dependencies)
if(BUILD_TESTING)
    list(APPEND zlac_test_dependencies Zlac8015dDriver)
endif()
hitchhike_package(Geometry Core/Geometry)
hitchhike_package(Entities Simulation/Entities DEPENDS Geometry)
hitchhike_package(Simulator Simulation/Simulator DEPENDS Entities Diagnostics)
if(BUILD_TESTING)
    list(APPEND zlac_test_dependencies Simulator)
endif()
hitchhike_package(Zlac8015d Simulation/HAL/Zlac8015d TESTS DEPENDS ModbusRtu Entities ${zlac_test_dependencies})
hitchhike_package(Storage Core/Storage TESTS)
hitchhike_package(SimulationInterfaces Core/Interfaces/Simulation)
hitchhike_package(SimulationDemo Simulation/Demo DEPENDS Communication MotorInterfaces SimulationInterfaces Simulator Zlac8015d Zlac8015dDriver)
hitchhike_package(NavigatorInterfaces Core/Interfaces/Controllers/NavigatorInterfaces)
hitchhike_package(LocalizerInterfaces Core/Interfaces/Controllers/LocalizerInterfaces)
hitchhike_package(Localizer Core/Controllers/Localizer DEPENDS Diagnostics LocalizerInterfaces)

# Load each installed ROS package's environment hooks after sourcing ROS.
file(WRITE "${stage}/setup.bash" [=[
for hitchhike_hook in "$(dirname "${BASH_SOURCE[0]}")"/share/*/local_setup.bash; do
    if [[ -f "$hitchhike_hook" ]]; then
        source "$hitchhike_hook"
    fi
done
unset hitchhike_hook
]=])
