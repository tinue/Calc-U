# calcu_add_preset_check(<name> PRODUCT <word> FILES <glob>… [EXCLUDE <file name>…] [FILL <script>])
#
# One CTest entry, calcu_preset_check.<name> (Frequent), that runs `calcu
# --product <word> check-preset` over the files: the run fails when a file
# fails. The files are looked up when the check runs, so a tree configured on
# another branch checks this one's. FILES are globs relative to the calling directory, or absolute
# (Calc-U-SDK's, below CALCU_SDK_DIR); EXCLUDE names
# files by their file name (the presets that wait for a later feature, by
# name); FILL is a CMake script run as `cmake -DIN=<file> -DOUT=<file> -P
# <script>` on each file first, which writes the file with its placeholders
# filled in (the VS Code templates in Calc-U-SDK). The product `test` is
# `calcu_test`, every other `calcu`.
set(CALCU_PRESETS_DIR ${CMAKE_CURRENT_LIST_DIR} CACHE INTERNAL "")

function(calcu_add_preset_check name)
  cmake_parse_arguments(P "" "PRODUCT;FILL" "FILES;EXCLUDE" ${ARGN})
  set(globs "")
  foreach(pattern ${P_FILES})
    if(NOT IS_ABSOLUTE ${pattern})
      set(pattern ${CMAKE_CURRENT_SOURCE_DIR}/${pattern})
    endif()
    list(APPEND globs ${pattern})
  endforeach()
  if(P_PRODUCT STREQUAL "test")
    set(program $<TARGET_FILE:calcu_test>)
  else()
    set(program $<TARGET_FILE:calcu>)
  endif()
  string(REPLACE ";" "|" globs "${globs}")
  string(REPLACE ";" "|" exclude "${P_EXCLUDE}")
  set(fill "")
  if(P_FILL)
    set(fill ${CMAKE_CURRENT_SOURCE_DIR}/${P_FILL})
  endif()
  calcu_add_test(calcu_preset_check.${name} frequent
                 COMMAND ${CMAKE_COMMAND} -DCALCU=${program} -DPRODUCT=${P_PRODUCT} "-DGLOBS=${globs}" "-DEXCLUDE=${exclude}"
                         "-DFILL=${fill}" -DWORK=${CMAKE_CURRENT_BINARY_DIR}/preset-check-${name}
                         -P ${CALCU_PRESETS_DIR}/RunPresetCheck.cmake)
endfunction()
