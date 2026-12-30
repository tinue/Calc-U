cmake_minimum_required(VERSION 3.21)

# Calc-U-1600 in the repository's root CMake project (option
# CALCU_PRODUCT_1600): the calcu1600_core / calcu1600_shared libraries,
# the Qt6 GUI app (with CALCU_FRONTEND_QT, via
# add_subdirectory(frontends/qt6)), the product's entry of the harness
# `calcu`, and the core/ + app/
# test suite as CTest targets (with CALCU_TESTS). Opening the
# repository root in CLion (or any CMake-aware IDE) gives run/debug
# configurations for all of them -- see the "CLion and other IDEs"
# section of the repository's docs/Building.md. Under Emscripten only the Web
# engine (calcu1600_web) and the wasm_smoke check (frontends/web/build.sh,
# tools/build_wasm_check.sh; both build in the root's build/web).
#
# CALCU_TESTS_DEBUG (the root's) builds core/ and the tests at -O0 for
# stepping through.

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  message(FATAL_ERROR "products/calc-u-1600 is part of the root CMake project: "
                      "configure the repository root, e.g. cmake -S ../.. -B ../../build/all")
endif()

# The macOS minimum (15.8, libsharpdx) and OBJCXX for the Qt6 app's .mm
# sources are the root project's. No find_package(Qt6) here: only
# frontends/qt6/CMakeLists.txt needs Qt.

# The suite runs ~3x faster at -O1 than at -O0, so a Debug build compiles
# Core and the tests at -O1 (calcu_debug_o1; CI builds RelWithDebInfo). To
# step through a failing test, configure a separate full-debug tree:
#   cmake -S ../.. -B ../../build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
#         -DCALCU_FRONTEND_QT=OFF -DCALCU_TESTS_DEBUG=ON

# -----------------------------------------------------------------------------
# The emulation core and the frontend-neutral app layer, two static
# libraries for every tree:
#
#   calcu1600_core    core/ -- the hardware (CPUs, machines, cards, loaders)
#   calcu1600_shared  app/  -- the app layer: everything above the core that
#                     isn't drawing (docs/developer/App-Layer.md); links
#                     calcu1600_core
#
# The source lists are globbed: every core/**/*.cpp and every app/**/*.cpp
# except app/tests/. calcu1600_core is compiled at -O1 in Debug unless
# CALCU_TESTS_DEBUG is ON (calcu_debug_o1, the root CMakeLists.txt).
# -----------------------------------------------------------------------------
set(CORE_ROOT   ${CMAKE_CURRENT_SOURCE_DIR}/core)
set(SHARED_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/app)

# libsharpdx: the root project's calcu_sharpdx (vendor/sharpdx/).

# The product's version: APP_VERSION of the Qt build.
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/frontends/qt6/CMakeLists.txt
     CALCU1600_VERSION_LINE REGEX "^set\\(APP_VERSION \"[0-9.]+\"\\)" LIMIT_COUNT 1)
string(REGEX REPLACE ".*\"([0-9.]+)\".*" "\\1" CALCU1600_VERSION "${CALCU1600_VERSION_LINE}")

# ---- The SC61860 family (PC-1403H and its kin), libraries of its own
add_subdirectory(sc61860)

# ---- calcu1600_core
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS ${CORE_ROOT}/*.cpp)
add_library(calcu1600_core STATIC ${CORE_SOURCES})
target_include_directories(calcu1600_core PUBLIC ${CORE_ROOT} ${CMAKE_CURRENT_SOURCE_DIR}/device)
target_compile_features(calcu1600_core PUBLIC cxx_std_20)
target_link_libraries(calcu1600_core PRIVATE calcu_warnings)
# The sources are UTF-8 without a BOM (U'á' literals, PC1600TypedInput.hpp);
# MSVC would read them in the ANSI codepage (C2015). Targets linking Qt got
# /utf-8 from Qt6::Platform; core/ and app/ don't link Qt, so set it here --
# PUBLIC, since everything that includes core/'s headers needs it too.
if(MSVC)
  target_compile_options(calcu1600_core PUBLIC /utf-8)
endif()
target_link_libraries(calcu1600_core PUBLIC calcu_sharpdx)
# The library (the root project's calcu_library): the machine interface,
# the settings file. Products do not configure on their own.
target_link_libraries(calcu1600_core PUBLIC calcu_library)
calcu_debug_o1(calcu1600_core)

# ---- calcu1600_shared
# app/ is C++20 and standard-library-only: no Qt, Cocoa or Emscripten
# headers, and single-threaded (docs/developer/App-Layer.md).
# Headers include their core dependencies relative to core/ ("PC1600/...")
# and each other as "app/...".
file(GLOB_RECURSE SHARED_SOURCES CONFIGURE_DEPENDS ${SHARED_ROOT}/*.cpp)
list(FILTER SHARED_SOURCES EXCLUDE REGEX "^${SHARED_ROOT}/tests/")
# The harness product entry is a target of its own:
# calcu1600_harness below, not in the Qt6 and Web builds.
list(FILTER SHARED_SOURCES EXCLUDE REGEX "/app/HarnessProduct\\.cpp$")
# The DAP server's product part: every tree but Emscripten -- the Web has
# no debugger client.
if(EMSCRIPTEN)
  list(FILTER SHARED_SOURCES EXCLUDE REGEX "/app/SharpDapProduct\\.cpp$")
endif()
add_library(calcu1600_shared STATIC ${SHARED_SOURCES})
# The Web page's test-only commands (library/CMakeLists.txt):
# a definition of the one file that holds them, so that switching the
# option compiles only it again.
if(CALCU_WEB_TEST_AIDS)
  set_source_files_properties(${SHARED_ROOT}/SharpWebPart.cpp PROPERTIES COMPILE_DEFINITIONS CALCU_WEB_TEST_AIDS)
endif()
target_include_directories(calcu1600_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(calcu1600_shared PRIVATE calcu_warnings)
target_link_libraries(calcu1600_shared PUBLIC calcu1600_core calcu1403_shared)

# -----------------------------------------------------------------------------
# WebAssembly (emcmake cmake on the repository root): only core/ + app/,
# the node smoke test (tools/build_wasm_check.sh) and the web client's
# engine -- no Qt, no harness, no CalcU1600CoreTests. The smoke test proves the
# frontend-neutral layers build and run for a web GUI.
# -----------------------------------------------------------------------------
if(EMSCRIPTEN)
  # app/ reports with exceptions; the core's jobs rethrow through them.
  # Native wasm exception handling, as Rust's wasm32-unknown-emscripten std
  # in libsharpdx-wasm.a uses it (Emscripten's JS-based -fexceptions would
  # leave its __cpp_exception tag unresolved).
  target_compile_options(calcu1600_core PUBLIC -fwasm-exceptions)
  add_executable(wasm_smoke ${CMAKE_CURRENT_SOURCE_DIR}/tools/wasm_smoke.cpp)
  target_link_libraries(wasm_smoke PRIVATE calcu1600_shared)
  # NODERAWFS: the smoke test reads roms/ and the bundled cards straight
  # from the host file system, run from the repo root under node.
  target_link_options(wasm_smoke PRIVATE -fwasm-exceptions -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1
                      -sENVIRONMENT=node -sEXIT_RUNTIME=1)

  # The web client's engine (frontends/web/build.sh copies it into
  # frontends/web/dist/wasm/): app/ behind frontends/web/bindings.cpp, for
  # the library's Web Worker (calcu_web_engine(), library/web/).
  calcu_web_engine(calcu1600_web SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/frontends/web/bindings.cpp
                   OUTPUT calcu1600-core EXPORT createCalcU1600Module ENVIRONMENT worker
                   LINK -sSTACK_SIZE=1MB
                        -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,getExceptionMessage,decrementExceptionRefcount)
  target_link_libraries(calcu1600_web PRIVATE calcu1600_shared)
  return()
endif()

# The compiled devices (not in the Web client, which cannot load any).
include(devices/devices.cmake)

# -----------------------------------------------------------------------------
# Qt6 GUI Application target
# -----------------------------------------------------------------------------
if(CALCU_FRONTEND_QT)
  add_subdirectory(frontends/qt6)
endif()

# The product entry of the harness `calcu` (library/harness/cli/).
# It finds the ROMs and the module definitions in the folders of the source
# tree, as the tests use them.
add_library(calcu1600_harness STATIC ${CMAKE_CURRENT_SOURCE_DIR}/app/HarnessProduct.cpp)
target_link_libraries(calcu1600_harness PUBLIC calcu1600_shared)
target_link_libraries(calcu1600_harness PRIVATE calcu_warnings)
target_compile_definitions(calcu1600_harness PRIVATE "CALCU1600_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\""
                                                     "CALCU1600_DEVICES_DIR=\"${CALCU1600_DEVICES_DIR}\""
                                                     "CALCU1600_VERSION=\"${CALCU1600_VERSION}\"")
add_dependencies(calcu1600_harness ${CALCU1600_DEVICES})
calcu_harness_add_product(calcu1600_harness cu1600::makeHarnessProduct)
# The same version in the DAP server's hello (app/SharpDapProduct.cpp).
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/app/SharpDapProduct.cpp PROPERTIES
                            COMPILE_DEFINITIONS "CALCU1600_VERSION=\"${CALCU1600_VERSION}\"")

# -----------------------------------------------------------------------------
# Test Suite target (CALCU_TESTS; the release packaging turns it off, which
# also spares the Windows runners a zlib)
# -----------------------------------------------------------------------------
if(CALCU_TESTS)
  include(models.cmake)
  find_package(ZLIB REQUIRED)

  file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/app/tests/*.cpp
  )
  # The machine state's tests have a program of their own (below).
  list(REMOVE_ITEM TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/machine_state_tests.cpp)

  # calcu1600_test_program(<name> <sources>…): a test program on the
  # harness entry and the one test runner (library/testing/, its
  # main() included), with tests/ and app/tests/ on its include path.
  function(calcu1600_test_program name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/app/tests)
    target_link_libraries(${name} PRIVATE calcu1600_harness calcu_test_runner calcu_warnings)
    calcu_debug_o1(${name})
  endfunction()

  # The tests on an app session (app/tests/SessionFixture.hpp: a session
  # and a cold boot per test, about half of the suite's time) are two
  # programs of their own, those of tests/ and those of app/tests/, so that
  # ctest runs the three side by side (the Frequent budget,
  # docs/test-groups.md); the support sources go into each.
  set(SESSION_TEST_SOURCES)
  set(APP_SESSION_TEST_SOURCES)
  set(SUPPORT_TEST_SOURCES)
  foreach(f ${TEST_SOURCES})
    if(NOT f MATCHES "_tests\\.cpp$")
      list(APPEND SUPPORT_TEST_SOURCES ${f})
      continue()
    endif()
    file(STRINGS ${f} uses REGEX "SessionFixture" LIMIT_COUNT 1)
    if(uses AND f MATCHES "/app/tests/")
      list(APPEND APP_SESSION_TEST_SOURCES ${f})
    elseif(uses)
      list(APPEND SESSION_TEST_SOURCES ${f})
    endif()
  endforeach()
  list(REMOVE_ITEM TEST_SOURCES ${SESSION_TEST_SOURCES} ${APP_SESSION_TEST_SOURCES})

  calcu1600_test_program(CalcU1600CoreTests ${TEST_SOURCES})
  target_link_libraries(CalcU1600CoreTests PRIVATE ZLIB::ZLIB)
  # The SDK's ROM sources (rom_source_agreement_tests.cpp; skipped without it).
  target_compile_definitions(CalcU1600CoreTests PRIVATE "CALCU_SDK_DIR=\"${CALCU_SDK_DIR}\""
                             "CALCU1600_DEVICES_DIR=\"${CALCU1600_DEVICES_DIR}\"")
  calcu1600_test_program(CalcU1600SessionTests ${SESSION_TEST_SOURCES} ${SUPPORT_TEST_SOURCES})
  calcu1600_test_program(CalcU1600AppSessionTests ${APP_SESSION_TEST_SOURCES} ${SUPPORT_TEST_SOURCES})

  # Test groups (docs/test-groups.md; calcu_add_test of the root
  # CMakeLists.txt): Frequent always, Longer and Checkpoint only with
  # CALCU_TESTS_LONGER / _CHECKPOINT; every entry runs in this directory.
  calcu_add_test_parts(CalcU1600CoreTests frequent 6 COMMAND CalcU1600CoreTests)
  calcu_add_test_parts(CalcU1600SessionTests frequent 4 COMMAND CalcU1600SessionTests)
  calcu_add_test_parts(CalcU1600AppSessionTests frequent 3 COMMAND CalcU1600AppSessionTests)
  # Every preset of the repository is read by the library's reader through
  # `calcu check-preset`; so are those of Calc-U-SDK's VS Code extension,
  # its templates filled in.
  set(CALCU1600_PRESET_GLOBS)
  set(CALCU1600_SDK_PRESET_GLOBS)
  foreach(ext ${CALCU1600_PC1500_EXTENSIONS})
    list(APPEND CALCU1600_SDK_PRESET_GLOBS ${CALCU_SDK_DIR}/vscode/calcu-debug/presets/*.${ext})
    list(APPEND CALCU1600_PRESET_GLOBS examples/*/*/*.${ext} examples/*/*/*/*.${ext} tests/fixtures/presets/*.${ext}
         dev/hardware-checks/*.${ext} dev/presets/*.${ext} docs/developer/screenshots/presets/*.${ext})
  endforeach()
  calcu_add_preset_check(CalcU1600Presets PRODUCT c1600 FILES ${CALCU1600_PRESET_GLOBS})
  if(EXISTS ${CALCU_SDK_DIR}/machines/pc1600)
    calcu_add_preset_check(CalcU1600SdkPresets PRODUCT c1600
                           FILES ${CALCU1600_SDK_PRESET_GLOBS})
    calcu_add_preset_check(CalcU1600Templates PRODUCT c1600
                           FILES ${CALCU_SDK_DIR}/machines/pc1600/templates/*/debug.*
                                 ${CALCU_SDK_DIR}/machines/pc1500/templates/*/debug.*
                           FILL tests/fill_vscode_templates.cmake)
  else()
    message(STATUS "Calc-U-1600: no Calc-U-SDK at ${CALCU_SDK_DIR}, its preset checks left out")
  endif()
  # No file above the core includes or names a machine class. CI runs it
  # with the core tests.
  calcu_add_test(CalcU1600CoreSeam frequent COMMAND sh tools/check_machine_includes.sh)
  # The PC-1500/1600 code and the SC61860 family do not include each other.
  calcu_add_test(CalcU1600FamilySeam frequent COMMAND sh tools/check_family_seam.sh)
  include(sc61860/tests/tests.cmake)
  # The library's source checks (calcu_product_source_checks): the ROM
  # lookup's allowed files are the host drive's own ROM
  # (core/Machine/SharpRoms.cpp) and the catalogue's ROM entries.
  calcu_product_source_checks(PREFIX CalcU1600 ROM_ALLOW core/Machine/SharpRoms.cpp core/Machine/SharpCatalogue.cpp)
  # The lists of models outside C++ are what tools/gen_models.py writes.
  if(Python3_FOUND)
    calcu_add_test(CalcU1600ModelLists frequent COMMAND ${Python3_EXECUTABLE} -I -B tools/gen_models.py --check)
  endif()
  # Open With offers the preset extension of every model on macOS, Windows and
  # Linux; on macOS .bas, .bbin, .bin as Alternate, no .rom.
  string(REPLACE ";" " " extensions "${CALCU1600_EXTENSIONS}")
  calcu_add_test(CalcU1600OpenWithTypes frequent
                 COMMAND sh ${CMAKE_SOURCE_DIR}/library/qt6/tests/check_open_with_types.sh Calc-U-1600
                         "${extensions}" "bas bbin bin")
  # The frontends take their colours from app/'s chrome (SharpChrome).
  calcu_add_test(CalcU1600ChromeColours frequent COMMAND sh ${CMAKE_SOURCE_DIR}/tools/check_chrome_colours.sh .)
  # The harness writes PC-1600 traces, tools/read_trace.py reads them
  # unchanged and names the banks (skipped without the ROMs; well under
  # 2 s: Frequent).
  if(Python3_FOUND AND NOT WIN32)
    calcu_add_test(CalcU1600TraceReader frequent COMMAND sh tests/read_trace_check.sh
                   PROPERTIES ENVIRONMENT CALCU=$<TARGET_FILE:calcu> SKIP_RETURN_CODE 77)
  endif()

  # The DAP server's cases, a program of their own so
  # that CalcU1600CoreTests' Frequent budget stays as it is (tests/dap/).
  file(GLOB DAP_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/dap/*.cpp)
  calcu1600_test_program(CalcU1600DapTests ${DAP_TEST_SOURCES})
  calcu_add_test(CalcU1600DapTests frequent COMMAND CalcU1600DapTests)
  # A DAP port outside 1024 to 65535 under the harness: `serve --dap 80`
  # ends with exit status 2.
  if(NOT WIN32)
    calcu_add_test(CalcU1600DapPortCheck frequent COMMAND sh tests/dap/dap_port_check.sh
                   PROPERTIES ENVIRONMENT CALCU=$<TARGET_FILE:calcu>)
  endif()
  # The repository's tools/dap_smoke.py with this product's scenarios
  # (tools/dap_scenarios.py) against `calcu --product c1600 serve --dap` (no
  # window). Where attach is built: the harness listens with attach's socket.
  # The scenarios load the presets of Calc-U-SDK's VS Code extension.
  if(Python3_FOUND AND NOT WIN32 AND CALCU_ATTACH AND EXISTS ${CALCU_SDK_DIR}/vscode/calcu-debug/presets)
    calcu_add_test(CalcU1600DapSmoke frequent
                   COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/dap_smoke.py --product c1600 --port 32170 --harness $<TARGET_FILE:calcu>)
    # The SC61860 models' (sc61860/tools/dap_scenarios.py), under the alias c1403.
    calcu_add_test(CalcU1600Sc61860DapSmoke frequent
                   COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/dap_smoke.py --product c1403 --port 32171 --harness $<TARGET_FILE:calcu>)
  endif()

  # The devices (tests/devices/): the loader, the test device on each plug and
  # the PC-1500's host drive, through the loader as the app uses them. A
  # program of its own, for the libraries it needs.
  set(probes ${CMAKE_CURRENT_BINARY_DIR}/test-devices)
  set(probe ${CMAKE_CURRENT_SOURCE_DIR}/tests/devices/probe)
  calcu1600_device(CalcU1600Probe NAME probe FOLDER ${probes}/good SOURCES ${probe}/probe.cpp)
  calcu1600_device(CalcU1600ProbeFolder NAME folder-probe FOLDER ${probes}/folder SOURCES ${probe}/probe.cpp
                   DEFINITIONS PROBE_FOLDER)
  calcu1600_device(CalcU1600ProbeAgain NAME same-name FOLDER ${probes}/bad SOURCES ${probe}/probe.cpp)
  calcu1600_device(CalcU1600ProbeLater NAME later-version FOLDER ${probes}/bad SOURCES ${probe}/probe.cpp
                   DEFINITIONS PROBE_VERSION=99)
  calcu1600_device(CalcU1600ProbeNoEntry NAME no-entry FOLDER ${probes}/bad SOURCES ${probe}/no_entry.cpp)
  calcu1600_test_program(CalcU1600DeviceTests ${CMAKE_CURRENT_SOURCE_DIR}/tests/devices/device_tests.cpp)
  add_dependencies(CalcU1600DeviceTests ${CALCU1600_DEVICES} CalcU1600Probe CalcU1600ProbeFolder CalcU1600ProbeAgain CalcU1600ProbeLater
                   CalcU1600ProbeNoEntry)
  target_compile_definitions(CalcU1600DeviceTests PRIVATE "PROBES_DIR=\"${probes}\"")
  calcu_add_test(CalcU1600DeviceTests frequent COMMAND CalcU1600DeviceTests)

  # The help. CalcU1600HelpTests compares
  # help/settings-keys.txt with the declaration and help.yaml's names with
  # the catalogue (a program of its own, so that CalcU1600CoreTests' budget stays);
  # tools/help checks the help and builds Calc-U-1600-help.zip into the
  # tree (the test suite builds the asset). Python 3, standard library.
  calcu1600_test_program(CalcU1600HelpTests ${CMAKE_CURRENT_SOURCE_DIR}/tests/help/help_tests.cpp)
  calcu_add_test(CalcU1600HelpTests frequent COMMAND CalcU1600HelpTests)
  calcu_add_help_tests(CalcU1600 calc-u-1600)
  calcu_add_catalog_check(CalcU1600 calc-u-1600/Calc-U-1600.catalog.yaml)

  # The product commands under
  # `c1600` and the harness entry through SharpAppPart, each test on a
  # `calcu` run of its own; a program of its own, so that CalcU1600CoreTests' budget
  # stays (tests/harness/).
  file(GLOB HARNESS_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/harness/*.cpp)
  calcu1600_test_program(CalcU1600HarnessTests ${HARNESS_TEST_SOURCES})
  calcu_add_test_parts(CalcU1600HarnessTests frequent 2 COMMAND CalcU1600HarnessTests)

  # The machine state, `state-save` / `state-restore` on
  # `calcu` runs (tests/machine_state_tests.cpp); a program of its own, so
  # that CalcU1600CoreTests' budget stays.
  calcu1600_test_program(CalcU1600MachineStateTests ${CMAKE_CURRENT_SOURCE_DIR}/tests/machine_state_tests.cpp)
  calcu_add_test(CalcU1600MachineStateTests frequent COMMAND CalcU1600MachineStateTests)

  # Longer: what a big change reaches (tools/test change).
  # Against frontends/web/dist/ (frontends/web/build.sh first); the WASM
  # smoke builds in build/web itself (Emscripten).
  # What builds in build/web (web-build): never at the same time.
  calcu_add_test(CalcU1600WebPlaywright longer COMMAND frontends/web/run-tests.sh PROPERTIES PROCESSORS 6)
  calcu_test_locks(CalcU1600WebPlaywright calcu1600-web)   # its ports
  calcu_add_test(CalcU1600WasmSmoke longer COMMAND tools/build_wasm_check.sh)
  calcu_test_locks(CalcU1600WasmSmoke web-build)
  # The runners' Longer TESTs (TEST_IN(longer, …)): the examples against
  # their reference runs; full speed with a breakpoint set, printed.
  calcu_add_test_parts(CalcU1600CoreTests.longer longer 6 COMMAND CalcU1600CoreTests --group longer)
  calcu_add_test(CalcU1600SessionTests.longer longer COMMAND CalcU1600SessionTests --group longer)
  # A Web dist/ built from a
  # ROM folder without one file names it and starts no calculator.
  if(NOT WIN32)
    calcu_add_test(CalcU1600RomMissingBuild longer COMMAND sh tests/rom_missing_build.sh)
    calcu_test_locks(CalcU1600RomMissingBuild calcu1600-web web-build)
    # A release Web dist/ (build.sh --release)
    # has no c1600.upload and no c1600.display-text; CI checks the dist/ it
    # zips the same way.
    calcu_add_test(CalcU1600WebNoTestAids checkpoint COMMAND sh tests/web_no_test_aids.sh)
    calcu_test_locks(CalcU1600WebNoTestAids web-build)
  endif()
  if(TARGET CalcU1600Qt)
    # The screenshot scenarios (one per help chapter) run as checks: every
    # shot is taken, into the build tree, not help/images/.
    # The GUI check scenarios (tests/gui/) run the same way, under their
    # names.
    file(GLOB CALCU1600_SCENARIOS ${CMAKE_CURRENT_SOURCE_DIR}/docs/developer/screenshots/guide/*.shots.yaml
                                  ${CMAKE_CURRENT_SOURCE_DIR}/tests/gui/*.shots.yaml)
    foreach(scenario ${CALCU1600_SCENARIOS})
      get_filename_component(name ${scenario} NAME_WE)
      # The check scenarios run offscreen: a window on the desktop would take
      # the focus, and the user's typing would land in the test. The guide's
      # need the desktop (`method: system`, native menus).
      set(shot_environment)
      if(scenario MATCHES "/tests/gui/")
        set(shot_environment ENVIRONMENT QT_QPA_PLATFORM=offscreen)
      endif()
      # The Debugger section with the server listening.
      set(shot_arguments)
      if(name STREQUAL "debugger-settings-disconnect")
        set(shot_arguments --dap 32177)
      endif()
      calcu_add_test(CalcU1600Shots.${name} checkpoint
                     COMMAND CalcU1600Qt --shots ${scenario} --shots-out ${CMAKE_CURRENT_BINARY_DIR}/shots-check/${name} ${shot_arguments}
                     PROPERTIES RUN_SERIAL TRUE ${shot_environment})
    endforeach()
    # The repository's tools/dap_smoke.py with this product's scenarios
    # against the Qt app (with its vscode_session).
    if(Python3_FOUND AND EXISTS ${CALCU_SDK_DIR}/vscode/calcu-debug/presets)
      calcu_add_test(CalcU1600DapSmokeQt longer
                     COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/dap_smoke.py --product c1600 --port 32169 --app $<TARGET_FILE:CalcU1600Qt>
                     PROPERTIES RUN_SERIAL TRUE ENVIRONMENT QT_QPA_PLATFORM=offscreen)
      calcu_add_test(CalcU1600Sc61860DapSmokeQt longer
                     COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/dap_smoke.py --product c1403 --port 32172 --app $<TARGET_FILE:CalcU1600Qt>
                     PROPERTIES RUN_SERIAL TRUE ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    endif()
  endif()

  # On request: pacing on the real clock, pictures.
  # The runner's Checkpoint TESTs: ten minutes per model on the real clock
  # (PC-1500A, then PC-1600).
  calcu_add_test(CalcU1600SessionTests.checkpoint request COMMAND CalcU1600SessionTests --group checkpoint
                 PROPERTIES TIMEOUT 1500)
  if(TARGET CalcU1600Qt)
    # A PC-1600 keeps one minute in the Qt6 frontend (the --pacing-probe
    # test hook of non-release builds), offscreen with a home of its own: the
    # user's settings (a startup model or preset) would change what runs.
    set(PROBE_HOME ${CMAKE_CURRENT_BINARY_DIR}/pacing-probe-home)
    file(MAKE_DIRECTORY ${PROBE_HOME})
    calcu_add_test(CalcU1600QtPacingProbe request COMMAND CalcU1600Qt --pacing-probe 60
                   PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    if(TEST CalcU1600QtPacingProbe)   # registered only with CALCU_TESTS_CHECKPOINT
      set_tests_properties(CalcU1600QtPacingProbe PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${PROBE_HOME}")
    endif()
    # The help's pictures into help/images/, one scenario per
    # help chapter (tools/make_screenshots.sh builds the app in build/app-1600).
    calcu_add_test(CalcU1600HelpPictures request COMMAND tools/make_screenshots.sh PROPERTIES RUN_SERIAL TRUE)
  endif()
endif()
