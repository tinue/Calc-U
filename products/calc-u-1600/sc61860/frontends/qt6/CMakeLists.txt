cmake_minimum_required(VERSION 3.21)
# The Calc-U-1403 Qt6 app, a subdirectory of the product in the repository's
# root CMake project. It does not configure on its own.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  message(FATAL_ERROR "frontends/qt6 is part of the root CMake project: "
                      "configure the repository root, e.g. cmake -S ../../../.. -B ../../../../build/all")
endif()
project(CalcU1403Qt CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

# Network: the component set's harness attach (CALCU_ATTACH) and the DAP
# server's socket (calcu_qt6_dap); Multimedia: the buzzer (the component
# set's calcu_qt6_audio).
find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Network)
qt_standard_project_setup()

# The one version is the product's APP_VERSION (its CMakeLists.txt): the
# generated Version.h, the macOS bundle (calcu_qt6_app) and the Windows
# installer (Version.iss) take it.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/app/Version.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h @ONLY)
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/Version.iss
     CONTENT "#define APP_VERSION \"@APP_VERSION@\"\n" @ONLY)

# The window's sources; the app adds main.cpp, CalcU1403QtTests its tests.
set(CALCU1403_QT_SOURCES
  app/MainWindow.cpp
  app/MachineController.cpp
  app/AppPaths.cpp
  resources/calc-u-1403.qrc)
# MACOSX_BUNDLE: a real .app (Contents/Resources holds the bundled ROMs);
# WIN32: the GUI subsystem, no console window.
qt_add_executable(CalcU1403Qt MACOSX_BUNDLE WIN32 app/main.cpp ${CALCU1403_QT_SOURCES})
if(WIN32)
  # The icon in the .exe itself (Explorer, Start Menu); the running
  # window's is QApplication::setWindowIcon in app/main.cpp.
  target_sources(CalcU1403Qt PRIVATE resources/windows/calc-u-1403.rc)
  calcu_windows_utf8(CalcU1403Qt)
endif()
target_include_directories(CalcU1403Qt PRIVATE app ${CMAKE_CURRENT_BINARY_DIR}/generated)
# generated/BuildId.h (the build ID, the package) and BuildTime.cpp, at each build.
calcu_build_id_header(CalcU1403QtBuildId ${CMAKE_CURRENT_SOURCE_DIR}/../.. CalcU1403Qt)
target_link_libraries(CalcU1403Qt PRIVATE Qt6::Widgets calcu1403_shared calcu_qt6 calcu_qt6_audio calcu_qt6_dap)
# The harness's product entry: `--serve` on the app's bundled files
# (library/qt6/HeadlessServe) in every build, harness attach in development
# and test builds (CALCU_ATTACH).
target_link_libraries(CalcU1403Qt PRIVATE calcu1403_harness calcu_qt6_serve)

# The ROM set as roms/fetch_roms.sh fetches it, loose in the app's data (not
# .qrc): the library's ROM lookup reads a real folder (DirectoryBundle), each
# model on its own files (RomPolicy::PerModel).
file(GLOB BUNDLED_ROM_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../../roms/*.bin)
calcu_qt6_bundle_files(CalcU1403Qt data ${BUNDLED_ROM_FILES})
# The PC-1360's fresh RAM cards, beside them.
file(GLOB BUNDLED_CARD_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resources/cards/*.ramcard.yaml)
calcu_qt6_bundle_files(CalcU1403Qt data ${BUNDLED_CARD_FILES})
# The CE-140F's bundled disks, Blank and Formatted (the library's, media/Floppy).
calcu_qt6_bundle_library_media(CalcU1403Qt)

# The app's name, the examples of examples/bundle.yaml, the licences, the
# macOS bundle and the install rules: the library's calcu_qt6_app
# (library/qt6/CMakeLists.txt). The icon is drawn by tools/gen_icon.py;
# tools/gen_qt_icons.sh writes AppIcon.icon, Assets.car, AppIcon.icns and the
# Linux and Windows icons from it.
calcu_qt6_app(CalcU1403Qt NAME Calc-U-1403 VERSION ${APP_VERSION})

# CalcU1403QtTests: the window put together from the shell, its session on
# the real ROMs (a bundle folder of the tests' own), offscreen, on the
# real clock; the repository's one runner with a QApplication
# (library/qt6/tests/QtTestMain.cpp).
if(CALCU_TESTS)
  # `--serve` gives the replies of `calcu --json serve` (library/qt6/tests/check_serve.cmake).
  calcu_add_test(CalcU1403QtServe frequent
                 COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:CalcU1403Qt> -DCALCU=$<TARGET_FILE:calcu> -DPRODUCT=c1403
                         -DNAME=Calc-U-1403 -DWORK=${CMAKE_CURRENT_BINARY_DIR}/serve-check
                         -P ${CMAKE_SOURCE_DIR}/library/qt6/tests/check_serve.cmake)
  find_package(Qt6 QUIET COMPONENTS Test)
  file(GLOB CALCU1403_QT_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*_tests.cpp)
  add_executable(CalcU1403QtTests ${CALCU1403_QT_SOURCES} ${CALCU1403_QT_TEST_SOURCES}
                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/QtFixture.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/../../../../library/qt6/tests/QtTestMain.cpp)
  set_target_properties(CalcU1403QtTests PROPERTIES AUTOMOC ON AUTORCC ON)
  calcu_qt6_moc_compat(CalcU1403QtTests)
  calcu_use_build_id(CalcU1403QtBuildId CalcU1403QtTests)
  target_include_directories(CalcU1403QtTests PRIVATE app tests ${CMAKE_CURRENT_BINARY_DIR}/generated
                             ${CMAKE_CURRENT_SOURCE_DIR}/../../../../library/testing)
  target_link_libraries(CalcU1403QtTests PRIVATE Qt6::Widgets calcu1403_shared calcu_qt6 calcu_qt6_audio calcu_qt6_dap)
  if(TARGET Qt6::Test)
    target_link_libraries(CalcU1403QtTests PRIVATE Qt6::Test)
    target_compile_definitions(CalcU1403QtTests PRIVATE CALCU_QT_TEST=1)
  endif()
  target_compile_definitions(CalcU1403QtTests PRIVATE "CALCU1403_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/../..\"")
  calcu_add_test(CalcU1403QtTests frequent COMMAND CalcU1403QtTests
                 WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../..
                 PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
  # An empty ROM folder, in a process of its own (the bundle folder is
  # chosen once per process).
  calcu_add_test(CalcU1403QtTests.romsMissing frequent
                 COMMAND ${CMAKE_COMMAND} -E env CALCU1403_QT_ROMS_MISSING=1 $<TARGET_FILE:CalcU1403QtTests> roms_missing_in_window
                 WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../..
                 PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endif()
