include(CMakeFindDependencyMacro)
find_dependency(ModbusRtu)
find_dependency(Entities)
include("${CMAKE_CURRENT_LIST_DIR}/Zlac8015dTargets.cmake")
