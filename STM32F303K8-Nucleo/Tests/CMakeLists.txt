cmake_minimum_required(VERSION 3.16)

project(cbot_unit_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

enable_testing()

set(FIRMWARE_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../Firmware/Core")

function(add_unit_test name source)
    add_executable(${name} ${source} ${ARGN})
    target_include_directories(${name} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/stubs"
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${FIRMWARE_CORE}/Inc"
    )
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_unit_test(test_buttons test_buttons.c "${FIRMWARE_CORE}/Src/buttons.c")
add_unit_test(test_pid test_pid.c "${FIRMWARE_CORE}/Src/pid.c")
add_unit_test(test_maze test_maze.c "${FIRMWARE_CORE}/Src/maze.c")
add_unit_test(test_utils test_utils.c "${FIRMWARE_CORE}/Src/utils.c")
