if(NOT ENGINE_EXE)
    message(FATAL_ERROR "ENGINE_EXE must be set")
endif()

set(UCI_INPUT "uci\nisready\nposition startpos\ngo movetime 200\nquit\n")
set(INPUT_FILE "${CMAKE_CURRENT_BINARY_DIR}/uci_smoke_input.txt")
file(WRITE "${INPUT_FILE}" "${UCI_INPUT}")

execute_process(
    COMMAND "${ENGINE_EXE}"
    INPUT_FILE "${INPUT_FILE}"
    OUTPUT_VARIABLE ENGINE_OUTPUT
    ERROR_VARIABLE ENGINE_ERROR
    RESULT_VARIABLE ENGINE_EXIT
    TIMEOUT 15
)

if(NOT ENGINE_EXIT EQUAL 0)
    message(FATAL_ERROR "Engine exited with code ${ENGINE_EXIT}\nStderr:\n${ENGINE_ERROR}\nStdout:\n${ENGINE_OUTPUT}")
endif()

if(NOT ENGINE_OUTPUT MATCHES "id name VChess")
    message(FATAL_ERROR "Missing 'id name VChess' in output:\n${ENGINE_OUTPUT}")
endif()

if(NOT ENGINE_OUTPUT MATCHES "uciok")
    message(FATAL_ERROR "Missing 'uciok' in output:\n${ENGINE_OUTPUT}")
endif()

if(NOT ENGINE_OUTPUT MATCHES "readyok")
    message(FATAL_ERROR "Missing 'readyok' in output:\n${ENGINE_OUTPUT}")
endif()

if(NOT ENGINE_OUTPUT MATCHES "bestmove [a-h][1-8][a-h][1-8][qrbn]?")
    message(FATAL_ERROR "Missing valid 'bestmove' in output:\n${ENGINE_OUTPUT}")
endif()

message(STATUS "UCI smoke test passed:\n${ENGINE_OUTPUT}")
