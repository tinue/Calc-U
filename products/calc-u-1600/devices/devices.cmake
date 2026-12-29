# The devices (device/CalcuDevice.hpp) this repository builds: shared
# libraries that Calc-U loads while it runs, never linked to it.
#
# calcu1600_device(<target> NAME <file name> FOLDER <folder> SOURCES …)
# builds <folder>/<name>.device.dylib, .so or .dll and gives its path as the
# target property CALCU_DEVICE_FILE.
function(calcu1600_device target)
  cmake_parse_arguments(D "" "NAME;FOLDER" "SOURCES;DEFINITIONS" ${ARGN})
  add_library(${target} MODULE ${D_SOURCES})
  if(WIN32)
    set(suffix .device.dll)
  elseif(APPLE)
    set(suffix .device.dylib)
  else()
    set(suffix .device.so)
  endif()
  # LIBRARY_ and RUNTIME_: a module's folder, by platform.
  set_target_properties(${target} PROPERTIES
    PREFIX "" OUTPUT_NAME ${D_NAME} SUFFIX ${suffix} DEBUG_POSTFIX ""
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
    LIBRARY_OUTPUT_DIRECTORY ${D_FOLDER} RUNTIME_OUTPUT_DIRECTORY ${D_FOLDER}
    CALCU_DEVICE_FILE ${D_FOLDER}/${D_NAME}${suffix})
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../device)
  target_compile_definitions(${target} PRIVATE ${D_DEFINITIONS})
  target_link_libraries(${target} PRIVATE calcu_warnings)
endfunction()

# The devices every desktop app and the harness bring.
set(CALCU1600_DEVICES_DIR ${CMAKE_CURRENT_BINARY_DIR}/devices)
calcu1600_device(CalcU1600HostDrive1500 NAME hostdrive-1500 FOLDER ${CALCU1600_DEVICES_DIR}
                 SOURCES ${CMAKE_CURRENT_LIST_DIR}/hostdrive-1500/hostdrive.cpp)
set(CALCU1600_DEVICES CalcU1600HostDrive1500)
