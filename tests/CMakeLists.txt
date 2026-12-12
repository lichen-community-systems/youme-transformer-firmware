cmake_minimum_required(VERSION 3.13)

project(youme-transformer-tests LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

set(REPOSITORY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(MQUICKJS_DIR ${REPOSITORY_DIR}/lib/mquickjs)
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)

if(NOT EXISTS ${REPOSITORY_DIR}/lib/unity/CMakeLists.txt)
    message(FATAL_ERROR
        "Unity is missing. Try: git submodule update --init lib/unity")
endif()

add_subdirectory(${REPOSITORY_DIR}/lib/unity unity)

set(TEST_COMPILE_OPTIONS -Wall -Wextra -Wpedantic -Wdouble-promotion -Wshadow -Wconversion -Wsign-conversion)
set(TEST_LINK_OPTIONS)
set(MQUICKJS_COMPILE_OPTIONS -w)

if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    list(APPEND TEST_COMPILE_OPTIONS
        -fsanitize=address,undefined -fno-sanitize-recover=all)
    list(APPEND TEST_LINK_OPTIONS -fsanitize=address,undefined)
    # The UndefinedBehaviorSanitizer rejects Micro QuickJS's offsetof macro, so build Micro QuickJS with only AddressSanitizer.
    list(APPEND MQUICKJS_COMPILE_OPTIONS -fsanitize=address)
endif()

option(COVERAGE "Record the host test coverage for llvm-cov" OFF)
if(COVERAGE)
    if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang" OR
        NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "The coverage build needs clang. Run ./measure-coverage.sh in the Nix development shell.")
    endif()

    list(APPEND TEST_COMPILE_OPTIONS
        -fprofile-instr-generate -fcoverage-mapping)
    list(APPEND TEST_LINK_OPTIONS -fprofile-instr-generate)
endif()

# Use the standard library from Micro QuickJS' mqjs REPL because the firmware's src/js-stdlib.c calls TinyUSB and the Pico SDK, which won't work on the host.
add_executable(mqjs-stdlib-generator
    ${MQUICKJS_DIR}/mqjs_stdlib.c
    ${MQUICKJS_DIR}/mquickjs_build.c
    ${MQUICKJS_DIR}/cutils.c
)
target_include_directories(mqjs-stdlib-generator PRIVATE ${MQUICKJS_DIR})
target_compile_definitions(mqjs-stdlib-generator PRIVATE _GNU_SOURCE)
target_compile_options(mqjs-stdlib-generator PRIVATE -w)

add_custom_command(
    OUTPUT ${GENERATED_DIR}/mquickjs_atom.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GENERATED_DIR}
    COMMAND mqjs-stdlib-generator -a > ${GENERATED_DIR}/mquickjs_atom.h
    DEPENDS mqjs-stdlib-generator
    VERBATIM
)

add_custom_command(
    OUTPUT ${GENERATED_DIR}/mqjs_stdlib.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GENERATED_DIR}
    COMMAND mqjs-stdlib-generator > ${GENERATED_DIR}/mqjs_stdlib.h
    DEPENDS mqjs-stdlib-generator
    VERBATIM
)

add_library(mquickjs-host STATIC
    ${MQUICKJS_DIR}/mquickjs.c
    ${MQUICKJS_DIR}/dtoa.c
    ${MQUICKJS_DIR}/libm.c
    ${MQUICKJS_DIR}/cutils.c
    ${GENERATED_DIR}/mquickjs_atom.h
)
target_include_directories(mquickjs-host SYSTEM PUBLIC ${MQUICKJS_DIR})
target_include_directories(mquickjs-host PRIVATE ${GENERATED_DIR})
# DEBUG_GC moves every object at each allocation, which the tests rely on to catch a JSValue used after its object moves.
target_compile_definitions(mquickjs-host PRIVATE DEBUG_GC _GNU_SOURCE)
target_compile_options(mquickjs-host PRIVATE ${MQUICKJS_COMPILE_OPTIONS})

add_library(js-stdlib-host STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/support/js-stdlib-host.c
    ${GENERATED_DIR}/mqjs_stdlib.h
)
target_include_directories(js-stdlib-host
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/support
    PRIVATE ${REPOSITORY_DIR}/include ${GENERATED_DIR}
)
target_compile_options(js-stdlib-host PRIVATE ${TEST_COMPILE_OPTIONS})
target_link_libraries(js-stdlib-host PUBLIC mquickjs-host)

add_subdirectory(${REPOSITORY_DIR}/lib/signaletic-midi-parser signaletic-midi-parser)
target_compile_options(signaletic_midi_parser PRIVATE ${TEST_COMPILE_OPTIONS})

include(${REPOSITORY_DIR}/src/code-generation/script-header.cmake)
configure_script_header(${REPOSITORY_DIR}/scripts/forward.js ${CMAKE_CURRENT_BINARY_DIR}/include/built-in-script.h BUILT_IN_SCRIPT)
configure_script_header(${REPOSITORY_DIR}/scripts/microtoner.js ${CMAKE_CURRENT_BINARY_DIR}/include/microtoner-script.h MICROTONER_SCRIPT)
configure_script_header(${REPOSITORY_DIR}/scripts/transpose.js ${CMAKE_CURRENT_BINARY_DIR}/include/transpose-script.h TRANSPOSE_SCRIPT)

add_library(firmware-host INTERFACE)
target_include_directories(firmware-host INTERFACE ${REPOSITORY_DIR}/include ${REPOSITORY_DIR}/tools/load-youme-script ${CMAKE_CURRENT_BINARY_DIR}/include)
target_include_directories(firmware-host SYSTEM INTERFACE ${REPOSITORY_DIR}/lib/lichen-cpp/include ${REPOSITORY_DIR}/lib/tread/include ${REPOSITORY_DIR}/lib/tread/drivers/grouped-sector ${REPOSITORY_DIR}/lib/tread/drivers/mock)
target_sources(firmware-host INTERFACE ${REPOSITORY_DIR}/src/js-engine-bindings.cpp)
target_link_libraries(firmware-host INTERFACE js-stdlib-host signaletic_midi_parser)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/test-*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/test-*.cpp
)

foreach(TEST_SOURCE ${TEST_SOURCES})
    get_filename_component(TEST_NAME ${TEST_SOURCE} NAME_WE)
    add_executable(${TEST_NAME} ${TEST_SOURCE})
    target_compile_options(${TEST_NAME} PRIVATE ${TEST_COMPILE_OPTIONS})
    target_link_options(${TEST_NAME} PRIVATE ${TEST_LINK_OPTIONS})
    target_link_libraries(${TEST_NAME} PRIVATE firmware-host unity::framework)
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endforeach()

find_program(NODE_EXECUTABLE node REQUIRED)
add_test(NAME web COMMAND ${NODE_EXECUTABLE} --test
    WORKING_DIRECTORY ${REPOSITORY_DIR}/tools/web)
