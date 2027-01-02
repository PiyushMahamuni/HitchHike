include(CMakeFindDependencyMacro)
find_dependency(Communication)
find_dependency(motor_interfaces)
include("${CMAKE_CURRENT_LIST_DIR}/ModbusRtuTargets.cmake")
