# Partie en C de l'APK : SDL3, le moteur, et main.c. Lancé par Gradle (platform/android/app).
cmake_minimum_required(VERSION 3.25)
project(hyper_dimension_android LANGUAGES C CXX)
get_filename_component(HD_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../.. ABSOLUTE)

set(SDL_SHARED ON CACHE BOOL "")
set(SDL_STATIC OFF CACHE BOOL "")
set(SDL_TEST_LIBRARY OFF CACHE BOOL "")
add_subdirectory(${HD_ROOT}/.tools/src/sdl sdl EXCLUDE_FROM_ALL)
add_subdirectory(${HD_ROOT} hyper_dimension)

set(session ${HD_ROOT}/platform/sdl)
add_library(main SHARED main.c ${session}/controls.c ${session}/crew.c ${session}/pace.c ${session}/session.c ${session}/speaker.c)
target_include_directories(main PRIVATE ${session})
target_link_libraries(main PRIVATE hd_engine SDL3::SDL3 hd_warnings)
