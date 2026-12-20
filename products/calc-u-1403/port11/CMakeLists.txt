# calcu1403_port11: the 11-pin port's devices as the computer sees them (the
# select, the CE-126P's bytes, the CE-140F's bytes and commands), on the
# standard library alone. Sharp-Data-Exchange-Hardware builds the same files
# into a microcontroller's firmware, so this target links nothing of Calc-U
# and sees no folder but its own: a dependency added here fails the build.
add_library(calcu1403_port11 STATIC
  Port11/Ce126pWire.cpp
  Port11/Ce140fDrive.cpp
  Port11/Ce140fWire.cpp)
target_include_directories(calcu1403_port11 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(calcu1403_port11 PUBLIC cxx_std_20)
target_link_libraries(calcu1403_port11 PRIVATE calcu_warnings)
calcu_debug_o1(calcu1403_port11)
