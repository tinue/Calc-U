# A Qt app's `--serve` against `calcu` (cmake -P; Frequent): the same
# command lines on standard input give the same replies, byte for byte,
# from the app on the files it carries and from `calcu --json serve` on the
# source tree; `about` names the product.
#   -DAPP=<the app's program> -DCALCU=<calcu> -DPRODUCT=<c1600|c1403>
#   -DNAME=<Calc-U-1600|Calc-U-1403> -DWORK=<a folder for the run>
foreach(v APP CALCU PRODUCT NAME WORK)
  if(NOT DEFINED ${v})
    message(FATAL_ERROR "check_serve.cmake needs -D${v}=…")
  endif()
endforeach()
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})
# Seven replies: `quit` gets none.
file(WRITE ${WORK}/commands.txt "about\ndisplay-text\ntype 12\nwait 500ms\ndisplay-text\nticks\npreset-list\nquit\n")

execute_process(COMMAND ${APP} --serve INPUT_FILE ${WORK}/commands.txt
                OUTPUT_VARIABLE app_out ERROR_VARIABLE app_err RESULT_VARIABLE app_rc TIMEOUT 120)
execute_process(COMMAND ${CALCU} --product ${PRODUCT} --json serve INPUT_FILE ${WORK}/commands.txt
                OUTPUT_VARIABLE calcu_out ERROR_VARIABLE calcu_err RESULT_VARIABLE calcu_rc TIMEOUT 120)
if(NOT app_rc EQUAL 0)
  message(FATAL_ERROR "${APP} --serve ended with ${app_rc}:\n${app_err}")
endif()
if(NOT calcu_rc EQUAL 0)
  message(FATAL_ERROR "calcu ended with ${calcu_rc}:\n${calcu_err}")
endif()
string(REGEX MATCHALL "\n" ends "${app_out}")
list(LENGTH ends replies)
if(NOT replies EQUAL 7)
  message(FATAL_ERROR "--serve gave ${replies} replies, not 7:\n${app_out}\n${app_err}")
endif()
string(FIND "${app_out}" "{\"done\":true,\"result\":{\"product\":\"${NAME}\",\"productWord\":\"${PRODUCT}\"" about)
if(NOT about EQUAL 0)
  message(FATAL_ERROR "--serve's about does not name ${NAME}:\n${app_out}")
endif()
if(NOT app_out STREQUAL calcu_out)
  message(FATAL_ERROR "--serve and calcu differ.\n--serve:\n${app_out}\ncalcu:\n${calcu_out}")
endif()
