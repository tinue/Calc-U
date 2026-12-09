# libsharpdx (Sharp-Data-Exchange's C ABI, README.md here) and its C++ face
# (SharpDx.hpp) as the target calcu_sharpdx, for every product with a
# program loader. Sources include "sharpdx/SharpDx.hpp".
#  - macOS: libsharpdx.a is committed (tools/sharpdx/refresh.sh).
#  - Linux/Windows: fetched by tools/sharpdx/fetch.sh into libsharpdx-linux.a
#    / sharpdx.lib -- different names, so a fetch never dirties the
#    committed macOS binary.
#  - Emscripten: libsharpdx-wasm.a (committed, tools/sharpdx/refresh.sh).
# CALCU_SHARPDX_DIR: a local libsharpdx instead, built from a Sharp-Data-Exchange
# checkout by tools/sharpdx/refresh.sh --local (build/sharpdx-local: the libraries
# and include/sharpdx/sharpdx.h), for trying an sde or cuasm change before its
# release (tools/run_qt.sh N --local). Never for a release.
set(CALCU_SHARPDX_DIR "" CACHE PATH "A local libsharpdx (tools/sharpdx/refresh.sh --local), not for a release")
if(CALCU_SHARPDX_DIR)
  message(WARNING "libsharpdx from ${CALCU_SHARPDX_DIR}: a local build, not for a release")
  set(SHARPDX_DIR ${CALCU_SHARPDX_DIR})
else()
  set(SHARPDX_DIR ${CMAKE_CURRENT_SOURCE_DIR})
endif()
if(EMSCRIPTEN)
  set(SHARPDX_LIB ${SHARPDX_DIR}/libsharpdx-wasm.a)
elseif(WIN32)
  set(SHARPDX_LIB ${SHARPDX_DIR}/sharpdx.lib)
elseif(APPLE)
  set(SHARPDX_LIB ${SHARPDX_DIR}/libsharpdx.a)
else()
  set(SHARPDX_LIB ${SHARPDX_DIR}/libsharpdx-linux.a)
endif()
if(NOT EXISTS ${SHARPDX_LIB})
  message(FATAL_ERROR "${SHARPDX_LIB} is missing -- run tools/sharpdx/fetch.sh (Linux/Windows) "
                      "or tools/sharpdx/refresh.sh (macOS, Emscripten)")
endif()

# The library with its C++ face (SharpDx.hpp, "sharpdx/SharpDx.hpp").
add_library(calcu_sharpdx STATIC SharpDx.cpp)
target_compile_features(calcu_sharpdx PUBLIC cxx_std_20)
# calcu_library: its JSON (sessions/Json) reads cuasm_assemble's answer.
target_link_libraries(calcu_sharpdx PUBLIC ${SHARPDX_LIB} calcu_library)
target_include_directories(calcu_sharpdx PUBLIC ${CMAKE_SOURCE_DIR}/vendor)
if(CALCU_SHARPDX_DIR)
  # Its sharpdx/sharpdx.h before the vendored one.
  target_include_directories(calcu_sharpdx BEFORE PUBLIC ${CALCU_SHARPDX_DIR}/include)
endif()
if(EMSCRIPTEN)
  target_compile_options(calcu_sharpdx PRIVATE -fwasm-exceptions)
endif()
# The vendored/fetched libs are sharpdx's serial-free build, so there's no
# libudev (Linux), IOKit (macOS) or serialport import lib (Windows) to link
# -- only Rust std's own Windows system libs, below.
if(WIN32)
  # `cargo build` links the Windows system import libs Rust's std needs
  # (sockets, CSPRNG seeding, futex-based sync, ...) into sde.exe
  # automatically; consuming the raw sharpdx.lib from CMake doesn't, so
  # without this the link fails with unresolved externals such as
  # __imp_freeaddrinfo (ws2_32). The authoritative list is the one rustc
  # reported for that exact build: Sharp-Data-Exchange's release packaging
  # captures `rustc --print=native-static-libs` into
  # native-libs-windows.txt and tools/sharpdx/fetch.sh vendors it next to
  # sharpdx.lib. Only a hand-placed sharpdx.lib without that file falls
  # back to the hardcoded guess.
  #
  # On *-pc-windows-msvc rustc's note is MSVC linker syntax (bare
  # `name.lib` names and the odd `/defaultlib:x`), not `-lname`, so it goes
  # in as raw link options: target_link_libraries would look for a library
  # literally named "/defaultlib:msvcrt" and fail.
  set(SHARPDX_NATIVE_LIBS_FILE ${SHARPDX_DIR}/native-libs-windows.txt)
  if(EXISTS ${SHARPDX_NATIVE_LIBS_FILE})
    file(READ ${SHARPDX_NATIVE_LIBS_FILE} SHARPDX_NATIVE_LIBS_RAW)
    string(STRIP "${SHARPDX_NATIVE_LIBS_RAW}" SHARPDX_NATIVE_LIBS_RAW)
    separate_arguments(SHARPDX_NATIVE_LINK_OPTS UNIX_COMMAND "${SHARPDX_NATIVE_LIBS_RAW}")
    message(STATUS "sharpdx: linking native libs from native-libs-windows.txt: ${SHARPDX_NATIVE_LINK_OPTS}")
    target_link_options(calcu_sharpdx PUBLIC ${SHARPDX_NATIVE_LINK_OPTS})
  else()
    set(SHARPDX_NATIVE_LIBS_FALLBACK ws2_32 userenv advapi32 bcrypt ntdll synchronization)
    message(STATUS "sharpdx: native-libs-windows.txt not found, using hardcoded fallback: ${SHARPDX_NATIVE_LIBS_FALLBACK}")
    target_link_libraries(calcu_sharpdx PUBLIC ${SHARPDX_NATIVE_LIBS_FALLBACK})
  endif()
endif()
