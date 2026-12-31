# Programme de trace : cœur de Mesen 2 (GPLv3, téléchargé et corrigé par scripts/bootstrap_tracer.sh) et hd_trace.cpp.
# Construit à part du projet : ni la bibliothèque ni les autres tests n'en dépendent.
cmake_minimum_required(VERSION 3.20)
project(hd_trace C CXX)
set(MESEN_DIR "" CACHE PATH "Sources de Mesen 2")
if(NOT EXISTS ${MESEN_DIR}/Core/Shared/Emulator.h)
  message(FATAL_ERROR "MESEN_DIR ne contient pas Mesen 2 (scripts/bootstrap_tracer.sh)")
endif()
set(CMAKE_CXX_STANDARD 17)
find_package(Threads REQUIRED)
file(GLOB_RECURSE MESEN_SOURCES ${MESEN_DIR}/Core/*.cpp ${MESEN_DIR}/Utilities/*.cpp ${MESEN_DIR}/Utilities/*.c
     ${MESEN_DIR}/Lua/*.c ${MESEN_DIR}/SevenZip/*.c)
add_library(mesen STATIC ${MESEN_SOURCES})
target_include_directories(mesen SYSTEM PUBLIC ${MESEN_DIR} ${MESEN_DIR}/Core ${MESEN_DIR}/Utilities)
target_compile_options(mesen PRIVATE -w)
target_link_libraries(mesen PUBLIC Threads::Threads)
add_executable(hd_trace hd_trace.cpp)
target_compile_options(hd_trace PRIVATE -Wall -Wextra)
target_link_libraries(hd_trace PRIVATE mesen)
