# cmake -DUV=<uv> -DCHECKER=<check_catalog.py> -DCATALOG=<file> -DEXAMPLES=<folder> -DLEFT_OUT=<folder,…> -P check_catalog.cmake
#
# Checks a product's program catalog, which is in the Vintage Catalog Browser's
# checkout, with the browser's own checker (the format, IDs given twice, files
# that are not there) and that every example is in it: one that is not is an
# error, but in a folder of LEFT_OUT (relative to EXAMPLES), whose examples are
# left out on purpose. EXAMPLES takes the place of the catalog's own `examples`.
execute_process(COMMAND ${UV} run --quiet --script ${CHECKER} --uncatalogued --folder examples=${EXAMPLES} ${CATALOG}
                RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
string(REPLACE ";" "," out "${out}")
string(REPLACE "\n" ";" lines "${out}")
set(missing "")
string(REPLACE "," ";" LEFT_OUT "${LEFT_OUT}")
foreach(line IN LISTS lines)
  if(line MATCHES "^uncatalogued: (.*)$")
    set(file "${CMAKE_MATCH_1}")
    set(left_out FALSE)
    foreach(folder IN LISTS LEFT_OUT)
      string(FIND "${file}" "$examples/${folder}/" at)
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
