cmake_minimum_required(VERSION 3.20)

project(metacore C)

if(NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR
        "MetaCore requires GCC or Clang with a GNU-compatible linker")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(METACORE_SOURCES
    source/metacore/metadata.c
    source/metacore/interfaces.c
    source/metacore/module_manager.c)

set(STANDARD_MODULES
    source/modules/metadata_core/metadata_core.c
    source/modules/counter/counter.c
    source/modules/monitor/monitor.c
    source/modules/console/console.c
    source/modules/cycle/cycle.c)

set(EXAMPLE_MODULES
    source/modules/metadata_core/metadata_core.c
    source/modules/example_values/example_values.c
    source/modules/example_randomizer/example_randomizer.c)

add_executable(example_1
    source/example_1_main.c
    ${METACORE_SOURCES}
    ${STANDARD_MODULES})

add_executable(example_2
    source/example_2_main.c
    ${METACORE_SOURCES}
    ${EXAMPLE_MODULES})

foreach(target example_1 example_2)
    target_include_directories(${target} PRIVATE source)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin")
    target_compile_options(${target} PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endforeach()
