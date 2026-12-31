cmake_minimum_required(VERSION 3.25)
project(hyper_dimension_hd VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(HD_WERROR "Traiter les avertissements comme des erreurs" ON)
add_library(hd_warnings INTERFACE)
target_compile_options(hd_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion $<$<BOOL:${HD_WERROR}>:-Werror>)

# Code reconstruit : bibliothèques sans dépendance à la plateforme.
add_library(hd_memory STATIC decomp/memory/sa1_bus.c)
target_include_directories(hd_memory PUBLIC decomp/memory)
target_link_libraries(hd_memory PRIVATE hd_warnings)

add_executable(bus_dump tools/verification/bus_dump.c)
target_link_libraries(bus_dump PRIVATE hd_memory hd_warnings)

find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(HD_ENV ${CMAKE_COMMAND} -E env PYTHONPATH=${CMAKE_SOURCE_DIR}/tools HD_BUS_DUMP=$<TARGET_FILE:bus_dump>)

add_custom_target(analyze COMMAND ${HD_ENV} ${Python3_EXECUTABLE} -m rom_analyzer
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} USES_TERMINAL COMMENT "Analyse de la ROM locale")

# Un test CTest par fichier : « ctest -j » les exécute en parallèle.
enable_testing()
foreach(name cpu/test_rom cpu/test_opcodes cpu/test_bus cpu/test_tracing sa1/test_tracer sa1/test_reference_roms
             sa1/test_compression gameplay/test_facts graphics/test_formats graphics/test_assets
             regression/test_repository regression/test_local_rom regression/test_execution regression/test_rendering)
  add_test(NAME ${name} COMMAND ${HD_ENV} ${Python3_EXECUTABLE} -m pytest -q -rs tests/${name}.py
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endforeach()
