# The SC61860 family's tests (included by the product's CMakeLists.txt, so
# they run in the product's folder, where roms/ and examples/ are).
set(SC61860 ${CMAKE_CURRENT_SOURCE_DIR}/sc61860)

file(GLOB SC61860_TEST_SOURCES CONFIGURE_DEPENDS ${SC61860}/tests/*.cpp)
add_executable(CalcU1600Sc61860Tests ${SC61860_TEST_SOURCES})
target_link_libraries(CalcU1600Sc61860Tests PRIVATE calcu1600_harness calcu_test_runner calcu_warnings)
target_compile_definitions(CalcU1600Sc61860Tests PRIVATE "CALCU_SDK_DIR=\"${CALCU_SDK_DIR}\"")
if(CALCU_WEB_TEST_AIDS)
  target_compile_definitions(CalcU1600Sc61860Tests PRIVATE CALCU_WEB_TEST_AIDS)
endif()
calcu_debug_o1(CalcU1600Sc61860Tests)
calcu_add_test(CalcU1600Sc61860Tests frequent COMMAND CalcU1600Sc61860Tests)

file(GLOB SC61860_DAP_TEST_SOURCES CONFIGURE_DEPENDS ${SC61860}/tests/dap/*.cpp)
add_executable(CalcU1600Sc61860DapTests ${SC61860_DAP_TEST_SOURCES})
target_link_libraries(CalcU1600Sc61860DapTests PRIVATE calcu1600_harness calcu_test_runner calcu_warnings)
target_compile_definitions(CalcU1600Sc61860DapTests PRIVATE "CALCU_SDK_DIR=\"${CALCU_SDK_DIR}\"")
calcu_debug_o1(CalcU1600Sc61860DapTests)
calcu_add_test(CalcU1600Sc61860DapTests frequent COMMAND CalcU1600Sc61860DapTests)

calcu_add_preset_check(CalcU1600Sc61860Presets PRODUCT c1403
                       FILES examples/*/*.pc1403h examples/*/*.pc1403 examples/*/*.pc1401 examples/*/*.pc1402
                             examples/*/*.pc1360)
if(EXISTS ${CALCU_SDK_DIR}/machines/pc1403)
  set(SC61860_SDK_PRESETS ${CALCU_SDK_DIR}/vscode/calcu-debug/presets)
  calcu_add_preset_check(CalcU1600Sc61860SdkPresets PRODUCT c1403
                         FILES ${SC61860_SDK_PRESETS}/*.pc1403h ${SC61860_SDK_PRESETS}/*.pc1403
                               ${SC61860_SDK_PRESETS}/*.pc1401 ${SC61860_SDK_PRESETS}/*.pc1402
                               ${SC61860_SDK_PRESETS}/*.pc1360)
  # Only a template that brings a preset (a ROM extension's) has one.
  file(GLOB template_presets ${CALCU_SDK_DIR}/machines/pc1403/templates/*/debug.*)
  if(template_presets)
    calcu_add_preset_check(CalcU1600Sc61860Templates PRODUCT c1403
                           FILES ${CALCU_SDK_DIR}/machines/pc1403/templates/*/debug.*
                           FILL tests/fill_vscode_templates.cmake)
  endif()
endif()

# The library's source checks over this family's own tree.
calcu_add_test(CalcU1600Sc61860NoOwnRomLookup frequent
               COMMAND sh ${CMAKE_SOURCE_DIR}/library/roms/tests/check_no_own_rom_lookup.sh sc61860
                       app/Product1403.cpp app/Product1403.hpp core/Machine/Models1403.cpp)
calcu_add_test(CalcU1600Sc61860NoOwnSession frequent
               COMMAND sh ${CMAKE_SOURCE_DIR}/library/sessions/tests/check_no_own_session.sh sc61860)

if(Python3_FOUND)
  # The checked-in cycle table matches PC-1403-Ref's opcode CSV, the CE-126P
  # font its character set (each skipped without it).
  calcu_add_test(CalcU1600Sc61860OpcodeTable frequent
                 COMMAND ${Python3_EXECUTABLE} -I -B sc61860/tools/gen_opcodes.py --check
                 PROPERTIES SKIP_RETURN_CODE 77)
  calcu_add_test(CalcU1600Ce126pFont frequent
                 COMMAND ${Python3_EXECUTABLE} -I -B sc61860/tools/gen_ce126p_font.py --check
                 PROPERTIES SKIP_RETURN_CODE 77)
endif()
# sc61860/app/Faceplate1403Layout.cpp is what faceplate/keys.py writes from the
# generator (no rendering). Where uv is: it brings the generator's fontTools.
find_program(CALCU_UV uv)
if(CALCU_UV)
  calcu_add_test(CalcU1600Sc61860FaceplateKeys frequent
                 COMMAND ${CMAKE_COMMAND} -E env PYTHONDONTWRITEBYTECODE=1
                         ${CALCU_UV} run --script sc61860/faceplate/keys.py --check)
endif()
if(Python3_FOUND AND NOT WIN32)
  # A short trace through the library's trace session, read by
  # sc61860/tools/read_trace.py; then the example ROM-Dev pass, its trace,
  # coverage and watch log read back (skipped without the ROMs).
  calcu_add_test(CalcU1600Sc61860TraceReader frequent COMMAND sh sc61860/tests/read_trace_check.sh
                 PROPERTIES ENVIRONMENT CALCU=$<TARGET_FILE:calcu> SKIP_RETURN_CODE 77)
  calcu_add_test(CalcU1600Sc61860RomDevRun frequent COMMAND sh sc61860/tests/rom_dev_run_check.sh
                 PROPERTIES ENVIRONMENT CALCU=$<TARGET_FILE:calcu> SKIP_RETURN_CODE 77)
endif()
