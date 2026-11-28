if(NOT DEFINED ORBITC OR NOT DEFINED ROOT)
  message(FATAL_ERROR "ORBITC and ROOT are required")
endif()
set(samples
  "${ROOT}/examples/rev9_runtime_parity.orb"
  "${ROOT}/examples/rev9_2_runtime_parity.orb"
  "${ROOT}/examples/olje_rev9_3.orb"
)
foreach(source IN LISTS samples)
  execute_process(COMMAND "${ORBITC}" run "${source}" RESULT_VARIABLE source_result OUTPUT_VARIABLE source_output ERROR_VARIABLE source_error)
  if(NOT source_result EQUAL 0)
    message(FATAL_ERROR "source Runtime failed for ${source}: ${source_error}")
  endif()
  execute_process(COMMAND "${ORBITC}" run-ir "${source}" RESULT_VARIABLE ir_result OUTPUT_VARIABLE ir_output ERROR_VARIABLE ir_error)
  if(NOT ir_result EQUAL 0)
    message(FATAL_ERROR "IR Runtime failed for ${source}: ${ir_error}")
  endif()
  if(NOT source_output STREQUAL ir_output)
    message(FATAL_ERROR "Runtime parity mismatch for ${source}\nSOURCE:\n${source_output}\nIR:\n${ir_output}")
  endif()
endforeach()
message(STATUS "ORBIT IR PARITY SUITE: ${samples} passed")
