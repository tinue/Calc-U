# The SC61860 family of Calc-U-1600 (PC-1403H, PC-1403, PC-1401, PC-1402,
# PC-1360, PC-1421): port11/ (the 11-pin port's devices), core/ (the CPU, the
# boards, the machines) and app/ (what the product's app layer asks of these
# models). Nothing here includes the PC-1500/1600 code, nor the reverse; only
# the product's app/ knows both (CalcU1600FamilySeam).

# ---- calcu1403_port11: the 11-pin port's devices, also built by other projects
add_subdirectory(port11)

# ---- calcu1403_core: the CPU, the boards, the machines
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/core/*.cpp)
add_library(calcu1403_core STATIC ${CORE_SOURCES})
target_include_directories(calcu1403_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_link_libraries(calcu1403_core PRIVATE calcu_warnings)
# The program loader's file formats and tokenizer: vendor/sharpdx.
target_link_libraries(calcu1403_core PUBLIC calcu_library calcu1403_port11 calcu_sharpdx)
calcu_debug_o1(calcu1403_core)

# ---- calcu1403_shared: app/
file(GLOB SHARED_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)
list(REMOVE_ITEM SHARED_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/app/HarnessProduct.cpp)
# The DAP server's part: every tree but Emscripten -- the Web has no
# debugger client.
if(EMSCRIPTEN)
  list(REMOVE_ITEM SHARED_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/app/DapProduct1403.cpp)
endif()
add_library(calcu1403_shared STATIC ${SHARED_SOURCES})
target_include_directories(calcu1403_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_link_libraries(calcu1403_shared PRIVATE calcu_warnings)
target_link_libraries(calcu1403_shared PUBLIC calcu1403_core)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/app/DapProduct1403.cpp PROPERTIES
                            COMPILE_DEFINITIONS "CALCU1403_VERSION=\"${CALCU1600_VERSION}\"")
if(CALCU_WEB_TEST_AIDS)
  set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/app/WebPart1403.cpp PROPERTIES
                              COMPILE_DEFINITIONS CALCU_WEB_TEST_AIDS)
endif()
if(EMSCRIPTEN)
  foreach(target calcu1403_core calcu1403_shared)
    target_compile_options(${target} PRIVATE -fwasm-exceptions)
  endforeach()
  return()
endif()

# ---- calcu1403_harness: the harness entry `c1403`
set(PRODUCT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
cmake_path(NORMAL_PATH PRODUCT_DIR)
string(REGEX REPLACE "/$" "" PRODUCT_DIR ${PRODUCT_DIR})
add_library(calcu1403_harness STATIC ${CMAKE_CURRENT_SOURCE_DIR}/app/HarnessProduct.cpp)
target_link_libraries(calcu1403_harness PUBLIC calcu1403_shared)
target_link_libraries(calcu1403_harness PRIVATE calcu_warnings)
target_compile_definitions(calcu1403_harness PRIVATE "CALCU1403_ROM_DIR=\"${PRODUCT_DIR}/roms\""
                                                     "CALCU1403_CARDS_DIR=\"${PRODUCT_DIR}/frontends/qt6/resources/cards\""
                                                     "CALCU1403_EXAMPLES_DIR=\"${PRODUCT_DIR}/examples\""
                                                     "CALCU1403_VERSION=\"${CALCU1600_VERSION}\"")
calcu_harness_add_product(calcu1403_harness c1403::makeHarnessProduct)
