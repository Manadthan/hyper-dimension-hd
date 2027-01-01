cmake_minimum_required(VERSION 3.25)
project(hyper_dimension_hd VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O3 -g -DNDEBUG")  # le contrôle du code reconstruit dure 20 % de moins qu'en -O2

option(HD_WERROR "Traiter les avertissements comme des erreurs" ON)
add_library(hd_warnings INTERFACE)
target_compile_options(hd_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion $<$<BOOL:${HD_WERROR}>:-Werror>
  $<$<C_COMPILER_ID:Clang>:-Wno-sign-conversion -Wno-enum-float-conversion>)   # GCC, lui, ne les met pas dans ces options

# Code reconstruit : bibliothèques sans dépendance à la plateforme.
add_library(hd_memory STATIC decomp/memory/machine.c decomp/memory/sa1_bus.c)
target_include_directories(hd_memory PUBLIC decomp/memory)
target_link_libraries(hd_memory PRIVATE hd_warnings)

add_library(hd_decomp STATIC
  decomp/audio/sound.c
  decomp/data/entries.c decomp/data/objects.c
  decomp/graphics/compression.c decomp/graphics/display.c decomp/graphics/graphics.c decomp/graphics/hud.c
  decomp/graphics/palettes.c decomp/graphics/stage.c decomp/graphics/text_map.c
  decomp/interrupts/frame.c
  decomp/main_cpu/animation.c decomp/main_cpu/camera.c decomp/main_cpu/commands.c decomp/main_cpu/damage.c
  decomp/main_cpu/fight.c decomp/main_cpu/fight_start.c decomp/main_cpu/fight_steps.c decomp/main_cpu/fighter.c decomp/main_cpu/movement.c decomp/main_cpu/situation.c
  decomp/main_cpu/reactions.c decomp/main_cpu/scenes.c decomp/main_cpu/states.c decomp/main_cpu/techniques.c
  decomp/main_cpu/stage_change.c decomp/main_cpu/walk.c
  decomp/main_cpu/characters/buu.c decomp/main_cpu/characters/cell.c decomp/main_cpu/characters/freezer.c
  decomp/main_cpu/characters/gohan.c decomp/main_cpu/characters/goku.c decomp/main_cpu/characters/gotenks.c
  decomp/main_cpu/characters/mr_buu.c decomp/main_cpu/characters/piccolo.c decomp/main_cpu/characters/shared.c
  decomp/main_cpu/characters/vegeta.c decomp/main_cpu/characters/vegetto.c
  decomp/main_cpu/computer/actions.c decomp/main_cpu/computer/decisions.c
  decomp/main_cpu/menus/dialogue.c decomp/main_cpu/menus/intro.c decomp/main_cpu/menus/menu.c decomp/main_cpu/menus/options.c
  decomp/main_cpu/menus/continue.c decomp/main_cpu/menus/ending.c decomp/main_cpu/menus/story.c
  decomp/main_cpu/menus/quote.c decomp/main_cpu/menus/select.c decomp/main_cpu/menus/settings.c decomp/main_cpu/menus/title.c
  decomp/main_cpu/menus/test_menu.c decomp/main_cpu/menus/tournament.c
  decomp/main_cpu/modes.c
  decomp/main_cpu/objects/object_table.c decomp/main_cpu/objects/object_tools.c
  decomp/main_cpu/objects/family_0.c decomp/main_cpu/objects/family_1.c decomp/main_cpu/objects/family_2.c
  decomp/main_cpu/objects/family_3.c decomp/main_cpu/objects/family_4.c decomp/main_cpu/objects/family_5.c
  decomp/main_cpu/objects/family_6.c decomp/main_cpu/objects/family_7.c decomp/main_cpu/objects/family_8.c
  decomp/main_cpu/objects/family_9.c decomp/main_cpu/objects/family_a.c
  decomp/sa1_cpu/beams.c decomp/sa1_cpu/collisions.c decomp/sa1_cpu/matrix.c decomp/sa1_cpu/object_hits.c
  decomp/sa1_cpu/sprites.c decomp/sa1_cpu/startup.c decomp/sa1_cpu/zoom.c)
target_include_directories(hd_decomp PUBLIC decomp/audio decomp/data decomp/graphics decomp/interrupts
                                            decomp/main_cpu decomp/main_cpu/characters decomp/main_cpu/computer
                                            decomp/main_cpu/menus decomp/main_cpu/objects decomp/sa1_cpu)
target_link_libraries(hd_decomp PUBLIC hd_memory PRIVATE hd_warnings)

# Pilote sonore : un programme à part, pour un autre processeur. Il ne partage rien avec le reste du code reconstruit.
add_library(hd_sound_driver STATIC decomp/audio/channels.c decomp/audio/driver.c decomp/audio/tracks.c)
target_include_directories(hd_sound_driver PUBLIC decomp/audio)
target_link_libraries(hd_sound_driver PRIVATE hd_warnings)

# Moteur : fait tourner le code reconstruit. Il ne connaît ni la plateforme ni les outils.
add_library(hd_engine STATIC engine/characters/forms.c engine/core/engine.c engine/core/timing.c engine/audio/dsp.c engine/audio/processor.c
            engine/graphics/classic/ppu.c engine/graphics/hd/canvas.c engine/graphics/hd/pack.c)
target_include_directories(hd_engine PUBLIC engine/characters engine/core engine/audio engine/graphics/classic engine/graphics/hd)
target_link_libraries(hd_engine PUBLIC hd_decomp hd_sound_driver PRIVATE hd_warnings m)

# L'APK a son propre projet, platform/android/jni, qui reprend ces bibliothèques ; ni bureau, ni outils, ni essais.
if(ANDROID)
  return()
endif()

# Version de bureau, construite seulement si SDL 3.4 est là (système, ou scripts/bootstrap_sdl.sh). Elle connaît le moteur, jamais l'inverse.
find_package(SDL3 3.4 CONFIG QUIET HINTS ${CMAKE_SOURCE_DIR}/.tools/sdl)
if(SDL3_FOUND)
  add_library(hd_session STATIC platform/sdl/controls.c platform/sdl/crew.c platform/sdl/pace.c platform/sdl/session.c platform/sdl/speaker.c)
  target_include_directories(hd_session PUBLIC platform/sdl)
  target_link_libraries(hd_session PUBLIC hd_engine SDL3::SDL3 PRIVATE hd_warnings)
  add_library(hd_desktop STATIC platform/desktop/preferences.c)
  target_include_directories(hd_desktop PUBLIC platform/desktop)
  target_link_libraries(hd_desktop PUBLIC hd_session PRIVATE hd_warnings)
  add_executable(hyper_dimension platform/desktop/main.c)
  target_link_libraries(hyper_dimension PRIVATE hd_desktop hd_warnings)
  add_executable(desktop_unit tests/platform/desktop_unit.c)
  target_link_libraries(desktop_unit PRIVATE hd_desktop hd_warnings)
else()
  message(STATUS "SDL 3.4 absent : pas de version de bureau (scripts/bootstrap_sdl.sh)")
endif()

add_executable(engine_check tools/verification/engine_check.c tools/verification/player.c)
target_link_libraries(engine_check PRIVATE hd_engine hd_warnings)

# Outil de comparaison avec l'original : il connaît le code reconstruit, jamais l'inverse.
add_executable(hd_check tools/verification/hd_check.c tools/verification/console.c tools/verification/cpu65816.c
                        tools/verification/player.c tools/verification/routines.c)
target_compile_definitions(hd_check PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(hd_check PRIVATE hd_decomp hd_warnings)

add_executable(spc_check tools/verification/spc_check.c tools/verification/spc700.c)
target_link_libraries(spc_check PRIVATE hd_sound_driver hd_warnings)

add_executable(driver_unit tests/audio/driver_unit.c)
target_link_libraries(driver_unit PRIVATE hd_sound_driver hd_warnings)

add_executable(decomp_unit tests/gameplay/decomp_unit.c)
target_link_libraries(decomp_unit PRIVATE hd_decomp hd_warnings)

add_executable(ppu_unit tests/graphics/ppu_unit.c)
target_link_libraries(ppu_unit PRIVATE hd_engine hd_warnings)

add_executable(canvas_unit tests/graphics/canvas_unit.c)
target_link_libraries(canvas_unit PRIVATE hd_engine hd_warnings)

add_executable(dsp_unit tests/audio/dsp_unit.c)
target_link_libraries(dsp_unit PRIVATE hd_engine hd_warnings)

add_executable(forms_unit tests/gameplay/forms_unit.c)
target_link_libraries(forms_unit PRIVATE hd_engine hd_warnings)

add_executable(engine_unit tests/gameplay/engine_unit.c)
target_link_libraries(engine_unit PRIVATE hd_engine hd_warnings)

add_executable(bus_dump tools/verification/bus_dump.c)
target_link_libraries(bus_dump PRIVATE hd_memory hd_warnings)

find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(HD_ENV ${CMAKE_COMMAND} -E env PYTHONPATH=${CMAKE_SOURCE_DIR}/tools HD_BUS_DUMP=$<TARGET_FILE:bus_dump>
    HD_CHECK=$<TARGET_FILE:hd_check> SPC_CHECK=$<TARGET_FILE:spc_check>
    ENGINE_CHECK=$<TARGET_FILE:engine_check> HYPER_DIMENSION=$<IF:$<TARGET_EXISTS:hyper_dimension>,${CMAKE_BINARY_DIR}/hyper_dimension,>)

add_custom_target(analyze COMMAND ${HD_ENV} ${Python3_EXECUTABLE} -m rom_analyzer
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} USES_TERMINAL COMMENT "Analyse de la ROM locale")

# Un test CTest par fichier : « ctest -j » les exécute en parallèle.
enable_testing()
foreach(name cpu/test_rom cpu/test_opcodes cpu/test_bus cpu/test_tracing cpu/test_decompiler sa1/test_tracer sa1/test_reference_roms
             sa1/test_compression gameplay/test_facts graphics/test_formats graphics/test_assets graphics/test_drawings
             regression/test_repository regression/test_local_rom regression/test_execution regression/test_rendering
             regression/test_decomp regression/test_tour
             regression/test_sound_driver regression/test_engine regression/test_canvas regression/test_forms regression/test_sound regression/test_desktop)
  add_test(NAME ${name} COMMAND ${HD_ENV} ${Python3_EXECUTABLE} -m pytest -q -rs tests/${name}.py
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endforeach()
# Ceux-ci occupent déjà quatre cœurs à eux seuls, ou mesurent un temps : ctest ne lance rien à côté.
set_tests_properties(regression/test_execution regression/test_decomp regression/test_tour regression/test_sound_driver regression/test_engine
                     regression/test_canvas regression/test_sound regression/test_desktop PROPERTIES PROCESSORS 4)
add_test(NAME gameplay/decomp_unit COMMAND decomp_unit)
add_test(NAME audio/driver_unit COMMAND driver_unit)
add_test(NAME audio/dsp_unit COMMAND dsp_unit)
add_test(NAME graphics/ppu_unit COMMAND ppu_unit)
add_test(NAME graphics/canvas_unit COMMAND canvas_unit)
add_test(NAME gameplay/forms_unit COMMAND forms_unit)
add_test(NAME gameplay/engine_unit COMMAND engine_unit)
if(SDL3_FOUND)
  add_test(NAME platform/desktop_unit COMMAND desktop_unit)
endif()
