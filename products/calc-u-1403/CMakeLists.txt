cmake_minimum_required(VERSION 3.21)

# Calc-U-1403 in the repository's root CMake project (option
# CALCU_PRODUCT_1403, off by default): the SC61860 core and the app/ layer
# (also in an Emscripten or iOS tree), the Qt6 app (with CALCU_FRONTEND_QT,
# frontends/qt6), the product entry of the harness `calcu` and the C++ test
# suite (CTest, with CALCU_TESTS).

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  message(FATAL_ERROR "products/calc-u-1403 is part of the root CMake project: "
                      "configure the repository root, e.g. cmake -S ../.. -B ../../build/all")
endif()

project(Calc-U-1403 LANGUAGES CXX)

# The product's version (release.yaml's `cmake` preset reads it).
set(APP_VERSION "0.4.0")

set(CORE_ROOT   ${CMAKE_CURRENT_SOURCE_DIR}/core)
set(SHARED_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/app)

# ---- calcu1403_port11: the 11-pin port's devices, also built by other projects
add_subdirectory(port11)

# ---- calcu1403_core: the CPU, the boards, the machines
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS ${CORE_ROOT}/*.cpp)
add_library(calcu1403_core STATIC ${CORE_SOURCES})
target_include_directories(calcu1403_core PUBLIC ${CORE_ROOT})
target_link_libraries(calcu1403_core PRIVATE calcu_warnings)
target_link_libraries(calcu1403_core PUBLIC calcu_library calcu1403_port11)
# The program loaders' file formats and tokenizer (vendor/sharpdx).
target_link_libraries(calcu1403_core PUBLIC calcu_sharpdx)
calcu_debug_o1(calcu1403_core)

# ---- calcu1403_shared: app/ without the harness entry: what every host builds on
file(GLOB SHARED_SOURCES CONFIGURE_DEPENDS ${SHARED_ROOT}/*.cpp)
list(REMOVE_ITEM SHARED_SOURCES ${SHARED_ROOT}/HarnessProduct.cpp)
# The DAP server's product part: every tree but Emscripten -- the Web has
# no debugger client.
if(EMSCRIPTEN)
  list(REMOVE_ITEM SHARED_SOURCES ${SHARED_ROOT}/DapProduct1403.cpp)
endif()
add_library(calcu1403_shared STATIC ${SHARED_SOURCES})
target_include_directories(calcu1403_shared PUBLIC ${SHARED_ROOT})
target_link_libraries(calcu1403_shared PRIVATE calcu_warnings)
target_link_libraries(calcu1403_shared PUBLIC calcu1403_core)

# The version in the DAP server's hello (app/DapProduct1403.cpp).
set_source_files_properties(${SHARED_ROOT}/DapProduct1403.cpp PROPERTIES
                            COMPILE_DEFINITIONS "CALCU1403_VERSION=\"${APP_VERSION}\"")

# The Web page's test-only commands (library/CMakeLists.txt): a definition
# of the one file that holds them, so that switching the option compiles
# only it again.
if(CALCU_WEB_TEST_AIDS)
  set_source_files_properties(${SHARED_ROOT}/WebPart1403.cpp PROPERTIES COMPILE_DEFINITIONS CALCU_WEB_TEST_AIDS)
endif()

# -----------------------------------------------------------------------------
# WebAssembly (emcmake cmake on the repository root, build/web): the Web
# client's engine (frontends/web/build.sh copies it into
# frontends/web/dist/wasm/): app/ behind frontends/web/bindings.cpp, for the
# library's Web Worker (calcu_web_engine(), library/web/). Native wasm
# exceptions, as calcu_library and the other engines use.
# -----------------------------------------------------------------------------
if(EMSCRIPTEN)
  foreach(target calcu1403_core calcu1403_shared)
    target_compile_options(${target} PRIVATE -fwasm-exceptions)
  endforeach()
  calcu_web_engine(calcu1403_web SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/frontends/web/bindings.cpp
                   OUTPUT calcu1403-core EXPORT createCalcU1403Module ENVIRONMENT worker
                   LINK -sSTACK_SIZE=1MB
                        -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,getExceptionMessage,decrementExceptionRefcount)
  target_link_libraries(calcu1403_web PRIVATE calcu1403_shared)
  return()
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  return()
endif()

# ---- The Qt6 app (CALCU_FRONTEND_QT), frontends/qt6
if(CALCU_FRONTEND_QT)
  add_subdirectory(frontends/qt6)
endif()

# ---- calcu1403_harness: the product entry of `calcu`, with the ROMs of roms/
add_library(calcu1403_harness STATIC ${SHARED_ROOT}/HarnessProduct.cpp)
target_link_libraries(calcu1403_harness PUBLIC calcu1403_shared)
target_link_libraries(calcu1403_harness PRIVATE calcu_warnings)
target_compile_definitions(calcu1403_harness PRIVATE "CALCU1403_ROM_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/roms\""
                                                     "CALCU1403_CARDS_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/frontends/qt6/resources/cards\""
                                                     "CALCU1403_EXAMPLES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/examples\""
                                                     "CALCU1403_VERSION=\"${APP_VERSION}\"")
calcu_harness_add_product(calcu1403_harness c1403::makeHarnessProduct)

# -----------------------------------------------------------------------------
# Tests (CALCU_TESTS): run from the product directory, so roms/ is found
# -----------------------------------------------------------------------------
if(CALCU_TESTS)
  file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
  add_executable(CalcU1403Tests ${TEST_SOURCES})
  target_link_libraries(CalcU1403Tests PRIVATE calcu1403_harness calcu_test_runner calcu_warnings)
  calcu_debug_o1(CalcU1403Tests)
  calcu_add_test(CalcU1403Tests frequent COMMAND CalcU1403Tests)
  # The SDK's ROM sources (rom_source_agreement_tests.cpp; skipped without it).
  target_compile_definitions(CalcU1403Tests PRIVATE "CALCU_SDK_DIR=\"${CALCU_SDK_DIR}\"")
  # The DAP server's cases (tests/dap/), a program of their own so that
  # CalcU1403Tests' Frequent budget stays as it is.
  file(GLOB DAP_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/dap/*.cpp)
  add_executable(CalcU1403DapTests ${DAP_TEST_SOURCES})
  target_compile_definitions(CalcU1403DapTests PRIVATE "CALCU_SDK_DIR=\"${CALCU_SDK_DIR}\"")
  target_link_libraries(CalcU1403DapTests PRIVATE calcu1403_harness calcu_test_runner calcu_warnings)
  calcu_debug_o1(CalcU1403DapTests)
  calcu_add_test(CalcU1403DapTests frequent COMMAND CalcU1403DapTests)
  # Every preset of the repository is read by the library's reader through
  # `calcu check-preset`; so are those of Calc-U-SDK's VS Code extension,
  # its templates filled in.
  calcu_add_preset_check(CalcU1403Presets PRODUCT c1403 FILES examples/*/*.pc1403h examples/*/*.pc1403
                         examples/*/*.pc1401 examples/*/*.pc1402)
  if(EXISTS ${CALCU_SDK_DIR}/machines/pc1403)
    calcu_add_preset_check(CalcU1403SdkPresets PRODUCT c1403
                           FILES ${CALCU_SDK_DIR}/vscode/calcu-debug/presets/*.pc1403h
                                 ${CALCU_SDK_DIR}/vscode/calcu-debug/presets/*.pc1403
                                 ${CALCU_SDK_DIR}/vscode/calcu-debug/presets/*.pc1401
                                 ${CALCU_SDK_DIR}/vscode/calcu-debug/presets/*.pc1402)
    # Since the SDK's decision 20 a program's template has no preset; a
    # template that brings one (a ROM extension's) is read when there is one.
    file(GLOB template_presets ${CALCU_SDK_DIR}/machines/pc1403/templates/*/debug.*)
    if(template_presets)
      calcu_add_preset_check(CalcU1403Templates PRODUCT c1403 FILES ${CALCU_SDK_DIR}/machines/pc1403/templates/*/debug.*
                             FILL tests/fill_vscode_templates.cmake)
    endif()
  else()
    message(STATUS "Calc-U-1403: no Calc-U-SDK at ${CALCU_SDK_DIR}, its preset checks left out")
  endif()
  # The file types the Qt6 app is opened with, on every platform.
  calcu_add_test(CalcU1403OpenWithTypes frequent
                 COMMAND sh ${CMAKE_SOURCE_DIR}/library/qt6/tests/check_open_with_types.sh Calc-U-1403 "pc1403h pc1403 pc1401 pc1402")
  # The Web part's test-only request is tested where it is built.
  if(CALCU_WEB_TEST_AIDS)
    target_compile_definitions(CalcU1403Tests PRIVATE CALCU_WEB_TEST_AIDS)
  endif()
  # The library's source checks (calcu_product_source_checks): the ROM
  # lookup's allowed files are the product's lookUpRoms() and the
  # catalogue's ROM entries; no session class of the product's own (app/,
  # and frontends/ where they are); no platform store for a setting in
  # frontends/.
  calcu_product_source_checks(PREFIX CalcU1403
                              ROM_ALLOW app/Product1403.cpp app/Product1403.hpp core/Machine/Models1403.cpp)
  # No colour literal in a frontend: its colours are app/Chrome1403's.
  calcu_add_test(CalcU1403ChromeColours frequent COMMAND sh ${CMAKE_SOURCE_DIR}/tools/check_chrome_colours.sh .)
  # The Web client, against frontends/web/dist/ (frontends/web/build.sh
  # first). A release Web dist/ (build.sh --release) has no test-only
  # request; it builds in build/web: serial.
  calcu_add_test(CalcU1403WebPlaywright longer COMMAND frontends/web/run-tests.sh)
  if(NOT WIN32)
    calcu_add_test(CalcU1403WebNoTestAids longer COMMAND sh tests/web_no_test_aids.sh PROPERTIES RUN_SERIAL TRUE)
  endif()
  if(Python3_FOUND)
    # The checked-in cycle table matches PC-1403-Ref's opcode CSV (skipped without it).
    calcu_add_test(CalcU1403OpcodeTable frequent
                   COMMAND ${Python3_EXECUTABLE} -I -B tools/gen_opcodes.py --check
                   PROPERTIES SKIP_RETURN_CODE 77)
    # The checked-in CE-126P font matches PC-1403-Ref's character set (skipped without it).
    calcu_add_test(CalcU1403Ce126pFont frequent
                   COMMAND ${Python3_EXECUTABLE} -I -B tools/gen_ce126p_font.py --check
                   PROPERTIES SKIP_RETURN_CODE 77)
  endif()
  # app/Faceplate1403Layout.cpp is what faceplate/keys.py writes from the
  # generator (no rendering). Where uv is: it brings the generator's fontTools.
  find_program(CALCU_UV uv)
  if(CALCU_UV)
    calcu_add_test(CalcU1403FaceplateKeys frequent
                   COMMAND ${CMAKE_COMMAND} -E env PYTHONDONTWRITEBYTECODE=1
                           ${CALCU_UV} run --script faceplate/keys.py --check)
  endif()
  # The harness writes a short trace through the library's trace session and
  # tools/read_trace.py reads it (skipped without the ROMs).
  if(Python3_FOUND AND NOT WIN32)
    calcu_add_test(CalcU1403TraceReader frequent COMMAND sh tests/read_trace_check.sh
                   PROPERTIES ENVIRONMENT CALCU=$<TARGET_FILE:calcu> SKIP_RETURN_CODE 77)
    # The example ROM-Dev pass, its trace, coverage and watch log read back.
    calcu_add_test(CalcU1403RomDevRun frequent COMMAND sh tests/rom_dev_run_check.sh
                   PROPERTIES ENVIRONMENT CALCU=$<TARGET_FILE:calcu> SKIP_RETURN_CODE 77)
  endif()
  # The repository's tools/dap_smoke.py with this product's scenarios
  # (tools/dap_scenarios.py) against `calcu --product c1403 serve --dap`
  # (no window; Longer). Where attach is built: the harness listens with
  # attach's socket.
  if(Python3_FOUND AND NOT WIN32 AND CALCU_ATTACH)
    calcu_add_test(CalcU1403DapSmoke longer
                   COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/dap_smoke.py --product c1403 --port 32141 --harness $<TARGET_FILE:calcu>
                   PROPERTIES RUN_SERIAL TRUE)
  endif()
  # The same against the Qt app.
  if(Python3_FOUND AND TARGET CalcU1403Qt)
    calcu_add_test(CalcU1403DapSmokeQt longer
                   COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/dap_smoke.py --product c1403 --port 32142 --app $<TARGET_FILE:CalcU1403Qt>
                   PROPERTIES RUN_SERIAL TRUE)
  endif()
endif()
