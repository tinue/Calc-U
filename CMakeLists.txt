cmake_minimum_required(VERSION 3.21)

# The one CMake project of the repository: the library, the
# cores, app layers, tests, tools and Qt6 frontends of every product. Local
# builds, IDEs, the harness and CI configure this file; the product
# directories are its subdirectories and do not configure on their own.
#
#   cmake -S . -B build/all -G Ninja                         # everything, Qt6 when found
#   cmake -S . -B build/tests -G Ninja -DCALCU_FRONTEND_QT=OFF  # cores and tests, no Qt
#   tools/test merge                                         # builds build/tests and runs its Frequent tests
#   emcmake cmake -S . -B build/web -G Ninja -DCMAKE_BUILD_TYPE=Release  # the Web engines
#
# Options:
#   CALCU_PRODUCT_59    Calc-U-59 (products/calc-u-59/)
#   CALCU_PRODUCT_1600  Calc-U-1600 (products/calc-u-1600/)
#   CALCU_FRONTEND_QT   the Qt6 desktop apps; without it nothing needs Qt
#   CALCU_TESTS         the products' test suites; the release packaging in
#                       CI turns them off (build/release, the Qt6 apps only)
#   CALCU_LIBRARY_TESTS the library's own test programs (with CALCU_TESTS);
#                       CI's core-tests jobs turn them off, its library job
#                       builds and runs them
#   CALCU_TESTS_LONGER      also the Longer group's tests: Playwright,
#                           the WASM smoke, XCUITest, the reference runs
#   CALCU_TESTS_CHECKPOINT  also the Checkpoint group's tests (release builds,
#                           screenshot scenarios) and those on request (pacing
#                           on the real clock, pictures)
#   CALCU_ASSERTS       keeps assert() in an optimized tree (tools/test)
#   CALCU_TESTS_DEBUG   the cores and test programs at -O0 in a Debug tree
#                       (else -O1: calcu_debug_o1 below), for stepping through
#   CALCU_SANITIZE      sanitizers for every target (below), the tree
#                       build/asan of docs/test-groups.md
#
# Test groups: every CTest entry carries the label frequent,
# longer, checkpoint or request. Without the two options a tree has only the
# Frequent group, so a plain ctest is the Frequent run. docs/test-groups.md
# says which group runs when.
#
# Under the Emscripten toolchain (emcmake) each product defines only its
# Web engine (calcu59_web, calcu1600_web) and Calc-U-1600's wasm_smoke check;
# frontends/web/build.sh of each product builds it in build/web and puts
# dist/ together. The Swift frontend's XCFramework:
# products/calc-u-59/frontends/swift/build_xcframework.sh configures this
# file for macOS, iOS and the iOS simulator in build/xcframework-59; the
# Xcode project runs it before every build.

# One minimum for the whole tree, before project(), so both products' Mac
# apps (the Qt6 builds) need the same macOS: 15.8, which the vendored
# libsharpdx is built for.
set(CMAKE_OSX_DEPLOYMENT_TARGET "15.8" CACHE STRING "Minimum macOS version")

if(APPLE)
  # The Qt6 component set and Calc-U-1600's Qt6 app have Objective-C++ sources.
  project(Calc-U LANGUAGES CXX OBJCXX)
else()
  project(Calc-U LANGUAGES CXX)
endif()

option(CALCU_PRODUCT_59 "Build Calc-U-59" ON)
option(CALCU_PRODUCT_1600 "Build Calc-U-1600" ON)
option(CALCU_FRONTEND_QT "Build the Qt6 desktop apps" ON)
option(CALCU_TESTS "Build the products' test suites" ON)
option(CALCU_LIBRARY_TESTS "Build the library's own test programs (with CALCU_TESTS)" ON)
option(CALCU_TESTS_LONGER "Also register the Longer group's tests" OFF)
option(CALCU_TESTS_CHECKPOINT "Also register the Checkpoint group's tests and those on request" OFF)
option(CALCU_ASSERTS "Keep assert() in an optimized build" OFF)
if(CALCU_ASSERTS)
  foreach(config RELEASE RELWITHDEBINFO MINSIZEREL)
    foreach(language CXX OBJCXX)
      string(REGEX REPLACE "[-/]DNDEBUG" "" CMAKE_${language}_FLAGS_${config} "${CMAKE_${language}_FLAGS_${config}}")
    endforeach()
  endforeach()
endif()
# Calc-U-SDK, the sibling repository with the VS Code extension, its presets
# and templates and the Python test kit: the tests of what it carries run
# against it, and are left out (with a note) when it is not there.
set(CALCU_SDK_DIR "${CMAKE_SOURCE_DIR}/../Calc-U-SDK" CACHE PATH "The Calc-U-SDK checkout the SDK tests run against")
get_filename_component(CALCU_SDK_DIR "${CALCU_SDK_DIR}" ABSOLUTE)
set(CALCU_CATALOG_BROWSER_DIR "${CMAKE_SOURCE_DIR}/../Vintage-Catalog-Browser" CACHE PATH "The Vintage Catalog Browser checkout with the program catalogs of the examples and their checker")
get_filename_component(CALCU_CATALOG_BROWSER_DIR "${CALCU_CATALOG_BROWSER_DIR}" ABSOLUTE)

option(CALCU_TESTS_DEBUG "Build the cores and the test programs at -O0 in Debug, for stepping through" OFF)

# CALCU_SANITIZE: the sanitizers every target is built with, as -fsanitize
# takes them (address,undefined; thread alone), and the standard library's
# own bounds checks (libc++ hardening, libstdc++ assertions) with them.
# A finding stops the program, so the test that ran into it fails. Not for
# MSVC or Emscripten.
set(CALCU_SANITIZE "" CACHE STRING "Sanitizers for every target (address,undefined or thread); empty for none")
if(CALCU_SANITIZE)
  if(MSVC OR EMSCRIPTEN)
    message(FATAL_ERROR "CALCU_SANITIZE needs Clang or GCC on macOS or Linux")
  endif()
  add_compile_options(-fsanitize=${CALCU_SANITIZE} -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=${CALCU_SANITIZE})
  add_compile_definitions(_GLIBCXX_ASSERTIONS _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
enable_testing()

# calcu_add_test(<name> <group> COMMAND <command…> [WORKING_DIRECTORY <dir>]
#                [PROPERTIES <property> <value> …])
# A CTest entry in its test group: <group> is frequent, longer,
# checkpoint or request, and becomes its label; a Longer entry is
# registered only with CALCU_TESTS_LONGER, a Checkpoint entry and one on
# request only with CALCU_TESTS_CHECKPOINT. It runs
# in the calling directory's source folder (the product directory) unless
# WORKING_DIRECTORY says otherwise.
function(calcu_add_test name group)
  cmake_parse_arguments(T "" "WORKING_DIRECTORY" "COMMAND;PROPERTIES" ${ARGN})
  if(NOT group MATCHES "^(frequent|longer|checkpoint|request)$")
    message(FATAL_ERROR "calcu_add_test(${name}): group ${group} is not frequent, longer, checkpoint or request")
  endif()
  if((group STREQUAL "longer" AND NOT CALCU_TESTS_LONGER) OR (group MATCHES "^(checkpoint|request)$" AND NOT CALCU_TESTS_CHECKPOINT))
    return()
  endif()
  if(NOT DEFINED T_WORKING_DIRECTORY)
    set(T_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  endif()
  add_test(NAME ${name} COMMAND ${T_COMMAND} WORKING_DIRECTORY ${T_WORKING_DIRECTORY})
  set_tests_properties(${name} PROPERTIES LABELS ${group} ${T_PROPERTIES})
endfunction()

# calcu_add_test_parts(<name> <group> <n> COMMAND <program> [<arguments>…] [the rest as calcu_add_test])
# A test program of the one runner as <n> entries, <name>.part1 to .part<n>,
# each with its share of the tests (--part), so that CTest runs them side by
# side. @PART@ in the arguments and properties is the part's number.
function(calcu_add_test_parts name group n)
  foreach(part RANGE 1 ${n})
    string(REPLACE "@PART@" "${part}" arguments "${ARGN}")
    list(FIND arguments COMMAND at)
    math(EXPR at "${at} + 2")   # after the program
    list(LENGTH arguments length)
    if(at EQUAL length)
      list(APPEND arguments --part ${part}/${n})
    else()
      list(INSERT arguments ${at} --part ${part}/${n})
    endif()
    calcu_add_test(${name}.part${part} ${group} ${arguments})
  endforeach()
endfunction()

# calcu_test_locks(<name> <lock>…): what an entry shares with others and holds
# alone while it runs, a build folder, a port, the simulator; nothing where the
# entry is not registered.
function(calcu_test_locks name)
  if(TEST ${name})
    set_property(TEST ${name} PROPERTY RESOURCE_LOCK ${ARGN})
  endif()
endfunction()

# calcu_build_id_header(<name> <product directory> <target…>): the calling
# directory's generated/BuildId.h with APP_BUILD_ID and APP_PACKAGE
# (CALCU_PACKAGE) and generated/BuildTime.cpp with calcuAppBuildTime()
# (tools/build-id.cmake), made again at each build of the targets, which
# include generated/ and compile BuildTime.cpp. calcu_use_build_id(<name>
# <target…>) gives both to more targets of the same directory.
set(CALCU_PACKAGE "" CACHE STRING "The package the Qt apps go into (AppImage, DMG, Windows installer); empty: self-built")
function(calcu_build_id_header name product)
  set(header ${CMAKE_CURRENT_BINARY_DIR}/generated/BuildId.h)
  set(time ${CMAKE_CURRENT_BINARY_DIR}/generated/BuildTime.cpp)
  add_custom_target(${name}
    COMMAND ${CMAKE_COMMAND} -DPRODUCT=${product} -DHEADER=${header} "-DPACKAGE=${CALCU_PACKAGE}"
            -DTIME_SOURCE=${time} -P ${CMAKE_SOURCE_DIR}/tools/build-id.cmake
    BYPRODUCTS ${header} ${time}
    COMMENT "Build ID and time of ${product}"
    VERBATIM)
  calcu_use_build_id(${name} ${ARGN})
endfunction()
function(calcu_use_build_id name)
  foreach(target ${ARGN})
    add_dependencies(${target} ${name})
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated/BuildTime.cpp)
  endforeach()
endfunction()

# calcu_add_help_tests(<prefix> <product>): <prefix>HelpCheck and
# <prefix>HelpBuild, Frequent: tools/help checks the product's help and
# builds its asset into the calling directory's tree (help/), so the test
# suite builds the asset too. Registered when Python 3 is found.
function(calcu_add_help_tests prefix product)
  if(Python3_FOUND)
    set(help ${Python3_EXECUTABLE} -I -B ${CMAKE_SOURCE_DIR}/tools/help)
    calcu_add_test(${prefix}HelpCheck frequent COMMAND ${help} check ${product} --quiet-warnings)
    calcu_add_test(${prefix}HelpBuild frequent
                   COMMAND ${help} build ${product} --quiet-warnings --out ${CMAKE_CURRENT_BINARY_DIR}/help)
  endif()
endfunction()

# calcu_add_catalog_check(<prefix> <catalog> [<folder>…]): <prefix>Catalog,
# Frequent: tools/check_catalog.cmake over the program catalog (in catalogs/
# of the Vintage Catalog Browser's checkout) and this tree's examples, with
# the folders of examples left out on purpose. Registered when the checkout
# and uv are there.
function(calcu_add_catalog_check prefix catalog)
  file(GLOB found CONFIGURE_DEPENDS ${CALCU_CATALOG_BROWSER_DIR}/catalogs/${catalog})
  set(checker ${CALCU_CATALOG_BROWSER_DIR}/docs/program-catalog/check_catalog.py)
  find_program(CALCU_UV uv)
  if(found AND EXISTS ${checker} AND CALCU_UV)
    string(REPLACE ";" "," folders "${ARGN}")   # a list would not survive the calls down to add_test
    calcu_add_test(${prefix}Catalog frequent
                   COMMAND ${CMAKE_COMMAND} -DUV=${CALCU_UV} -DCHECKER=${checker} -DCATALOG=${found}
                           -DEXAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples "-DLEFT_OUT=${folders}"
                           -P ${CMAKE_SOURCE_DIR}/tools/check_catalog.cmake)
  endif()
endfunction()

# The warnings of every target the repository compiles (linked PRIVATE):
# -Wall -Wextra, or MSVC's /W4 with /utf-8 (the sources are UTF-8 without a
# BOM; MSVC would read them in the ANSI code page). Not
# -Wmissing-field-initializers: an aggregate initialized up to its last
# needed member leaves the rest to their default member initializers, as
# intended. Apple's linker warns about a static library named twice, which
# CMake does on purpose for libraries that use each other.
add_library(calcu_warnings INTERFACE)
if(MSVC)
  target_compile_options(calcu_warnings INTERFACE /W4 /utf-8)
else()
  target_compile_options(calcu_warnings INTERFACE -Wall -Wextra -Wno-missing-field-initializers)
endif()
if(APPLE)
  include(CheckLinkerFlag)
  check_linker_flag(CXX "-Wl,-no_warn_duplicate_libraries" CALCU_LD_NO_DUPLICATE_WARNING)
  if(CALCU_LD_NO_DUPLICATE_WARNING)
    target_link_options(calcu_warnings INTERFACE "-Wl,-no_warn_duplicate_libraries")
  endif()
endif()

# calcu_debug_o1(<target>…): a core or a test program at -O1 in Debug, so
# that the ROM-driven tests stay usable (about three times faster than -O0);
# CALCU_TESTS_DEBUG keeps -O0 for stepping through a failing test.
function(calcu_debug_o1)
  if(NOT MSVC AND NOT CALCU_TESTS_DEBUG)
    foreach(t ${ARGN})
      target_compile_options(${t} PRIVATE $<$<CONFIG:Debug>:-O1>)
    endforeach()
  endif()
endfunction()

if(CALCU_FRONTEND_QT AND APPLE AND NOT DEFINED CMAKE_PREFIX_PATH)
  # Homebrew's Qt, for both products' frontends.
  foreach(prefix /opt/homebrew/opt/qt /usr/local/opt/qt)
    if(EXISTS ${prefix})
      list(APPEND CMAKE_PREFIX_PATH ${prefix})
      break()
    endif()
  endforeach()
endif()

# Python 3 for the tests that run a script (the help tool, the trace
# readers, the harness's Python helper); a test without it is not registered.
if(CALCU_TESTS)
  find_package(Python3 COMPONENTS Interpreter QUIET)
endif()

# The program's code page on Windows is UTF-8 (from Windows 10 1903 on): its
# arguments, and a path that didn't come through files/Files.hpp.
function(calcu_windows_utf8 target)
  if(MSVC)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/library/windows/utf8.manifest)
  endif()
endfunction()

add_subdirectory(library)

# libsharpdx, the program loaders' file formats and tokenizer
# (Calc-U-1600): only where the product needs it, so a tree without it needs
# no fetched library.
if(CALCU_PRODUCT_1600)
  add_subdirectory(vendor/sharpdx)
endif()

if(CALCU_PRODUCT_59)
  add_subdirectory(products/calc-u-59)
endif()
if(CALCU_PRODUCT_1600)
  add_subdirectory(products/calc-u-1600)
endif()
