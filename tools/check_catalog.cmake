# cmake -DUV=<uv> -DCHECKER=<check_catalog.py> -DCATALOG=<file> -DLEFT_OUT=<folder;…> -P check_catalog.cmake
#
# Checks a product's program catalog with the Vintage Catalog Browser's own
# checker (the format, IDs given twice, files that are not there) and that every
# example is in it: one that is not is an error, but in a folder of LEFT_OUT
# (relative to the catalog), whose examples are left out on purpose.
execute_process(COMMAND ${UV} run --quiet --script ${CHECKER} --uncatalogued ${CATALOG}
                RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
string(REPLACE ";" "," out "${out}")
string(REPLACE "\n" ";" lines "${out}")
set(missing "")
foreach(line IN LISTS lines)
  if(line MATCHES "^uncatalogued: (.*)$")
    set(file "${CMAKE_MATCH_1}")
    set(left_out FALSE)
    foreach(folder IN LISTS LEFT_OUT)
      string(FIND "${file}" "${folder}/" at)
      if(at EQUAL 0)
        set(left_out TRUE)
      endif()
    endforeach()
    if(NOT left_out)
      string(APPEND missing "  ${file}\n")
    endif()
  elseif(line AND NOT line MATCHES "^warning: ")
    message(STATUS "${line}")
  endif()
endforeach()
if(NOT status EQUAL 0)
  message(FATAL_ERROR "${CATALOG} (${status}):\n${out}${err}")
endif()
if(missing)
  message(FATAL_ERROR "not in ${CATALOG}, nor in a folder left out on purpose:\n${missing}")
endif()
