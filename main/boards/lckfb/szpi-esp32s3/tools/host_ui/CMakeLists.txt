cmake_minimum_required(VERSION 3.16)
project(animal_ui_check C CXX)
set(CMAKE_CXX_STANDARD 17)

# Build against the same LVGL release as the firmware. App/audio stubs below
# isolate UI behavior; they do not validate the embedded audio or application.
set(LVGL_SOURCE_DIR "" CACHE PATH "Path to a checkout of LVGL v9.5.0")
if(NOT EXISTS "${LVGL_SOURCE_DIR}/lvgl.h")
    message(FATAL_ERROR "Pass -DLVGL_SOURCE_DIR=/path/to/lvgl-v9.5.0")
endif()
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE STRING "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
add_subdirectory("${LVGL_SOURCE_DIR}" lvgl-build)
get_filename_component(BOARD "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
add_executable(check check.cc "${BOARD}/animal_touch_game.cc" "${BOARD}/listen_pick_touch.cc" "${BOARD}/animal_game_font.c" "${BOARD}/animal_game_photos.c")
target_include_directories(check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(check PRIVATE -UNDEBUG)
target_link_libraries(check lvgl m)

add_executable(dot_check dot_check.cc "${BOARD}/dot_tap_game.cc" "${BOARD}/animal_game_font.c")
target_include_directories(dot_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(dot_check PRIVATE -UNDEBUG)
target_link_libraries(dot_check lvgl m)

add_executable(menu_check menu_check.cc "${BOARD}/clock_tool.cc" "${BOARD}/clock_digits_font.c" "${BOARD}/photo_puzzle_game.cc" "${BOARD}/puzzle_game_assets.cc" "${BOARD}/animal_touch_game.cc" "${BOARD}/transport_touch_game.cc" "${BOARD}/listen_pick_touch.cc" "${BOARD}/dot_tap_game.cc" "${BOARD}/bubble_game.cc" "${BOARD}/paint_game.cc" "${BOARD}/music_box_game.cc" "${BOARD}/xylophone_game.cc" "${BOARD}/tilt_ball_game.cc" "${BOARD}/block_stack_game.cc" "${BOARD}/toy_shelf.cc" "${BOARD}/animal_game_font.c" "${BOARD}/animal_game_photos.c" "${BOARD}/transport_game_assets.cc")
target_include_directories(menu_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(menu_check PRIVATE -UNDEBUG)
target_link_libraries(menu_check lvgl m)

add_executable(puzzle_check puzzle_check.cc "${BOARD}/photo_puzzle_game.cc" "${BOARD}/animal_game_font.c" "${BOARD}/puzzle_game_assets.cc")
target_include_directories(puzzle_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(puzzle_check PRIVATE -UNDEBUG)
target_link_libraries(puzzle_check lvgl m)

add_executable(clock_check clock_check.cc "${BOARD}/clock_tool.cc" "${BOARD}/clock_digits_font.c" "${BOARD}/animal_game_font.c")
target_include_directories(clock_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(clock_check PRIVATE -UNDEBUG)
target_link_libraries(clock_check lvgl m)

add_executable(gentle_check gentle_check.cc
    "${BOARD}/bubble_game.cc" "${BOARD}/paint_game.cc" "${BOARD}/music_box_game.cc"
    "${BOARD}/xylophone_game.cc" "${BOARD}/tilt_ball_game.cc" "${BOARD}/animal_game_font.c")
target_include_directories(gentle_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(gentle_check PRIVATE -UNDEBUG)
target_link_libraries(gentle_check lvgl m)

add_executable(block_check block_check.cc "${BOARD}/block_stack_game.cc" "${BOARD}/animal_game_font.c")
target_include_directories(block_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_options(block_check PRIVATE -UNDEBUG)
target_link_libraries(block_check lvgl m)

add_executable(face_check face_check.cc "${BOARD}/live_face.cc")
target_include_directories(face_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stubs" "${BOARD}")
target_compile_definitions(face_check PRIVATE LIVE_FACE_HOST)
target_compile_options(face_check PRIVATE -UNDEBUG)
target_link_libraries(face_check lvgl m)
