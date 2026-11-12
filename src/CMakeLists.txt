# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/*.*)

idf_component_register(SRCS ${app_sources})

idf_component_get_property(modbus_dir espressif__esp-modbus COMPONENT_DIR)
target_include_directories(${COMPONENT_LIB} PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    "${modbus_dir}/freemodbus/common"
    "${modbus_dir}/freemodbus/modbus/include"
    "${modbus_dir}/freemodbus/port")
target_compile_definitions(${COMPONENT_LIB} PRIVATE HALMET_MODBUS_ESPIDF=1)
