cmake_minimum_required(VERSION 3.16)
project(drag_racing VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# ------------------------------------------------------------------------------
# 1. Raylib (uses local third_party/raylib if present, otherwise FetchContent)
# ------------------------------------------------------------------------------
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/raylib/CMakeLists.txt")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/raylib" raylib_build EXCLUDE_FROM_ALL)
else()
    find_package(raylib 5.0 QUIET)
    if(NOT raylib_FOUND)
        FetchContent_Declare(
            raylib
            GIT_REPOSITORY https://github.com/raysan5/raylib.git
            GIT_TAG 5.5
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(raylib)
    endif()
endif()

# ------------------------------------------------------------------------------
# 2. nlohmann/json (uses vendored header if present, otherwise FetchContent)
# ------------------------------------------------------------------------------
set(NLOHMANN_LOCAL_INC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/include")
if(NOT EXISTS "${NLOHMANN_LOCAL_INC}/nlohmann/json.hpp")
    find_package(nlohmann_json 3.11 QUIET)
    if(NOT nlohmann_json_FOUND)
        FetchContent_Declare(
            nlohmann_json
            GIT_REPOSITORY https://github.com/nlohmann/json.git
            GIT_TAG v3.11.3
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(nlohmann_json)
    endif()
endif()

# ------------------------------------------------------------------------------
# 3. Drag Racing Target Sources
# ------------------------------------------------------------------------------
set(DRAG_SOURCES
    main.cpp
    core/app.cpp
    core/screenshot_tour.cpp
    core/game_db.cpp
    core/car_care.cpp
    core/crash_log.cpp
    core/save_manager.cpp
    core/localization.cpp
    core/save_sync.cpp
    core/player_pads.cpp
    core/ota_updater.cpp
    core/video.cpp
    core/unzip.cpp
    core/windows_update.cpp
    core/input_manager.cpp
    core/haptics.cpp
    core/share_code.cpp
    core/photo_store.cpp
    physics/vehicle_setup.cpp
    physics/car_class.cpp
    physics/drag_physics.cpp
    physics/run_recorder.cpp
    physics/auto_tune.cpp
    physics/dyno_sim.cpp
    audio/engine_synth.cpp
    audio/engine_state.cpp
    audio/engine_voice.cpp
    audio/engine_start.cpp
    audio/music_voice.cpp
    render/particle_system.cpp
    render/fx_textures.cpp
    render/hand_paint.cpp
    render/vinyl_art.cpp
    render/icon_art.cpp
    render/wheel_art.cpp
    render/car_renderer.cpp
    render/car_renderer_hd.cpp
    render/track_renderer.cpp
    ui/hud_renderer.cpp
    ui/ui_screens.cpp
    ui/ui_home.cpp
    ui/ui_sync.cpp
    ui/ui_versus.cpp
    ui/ui_shop.cpp
    ui/ui_challenge.cpp
    ui/ui_replay.cpp
    ui/ui_slip.cpp
    ui/ui_events.cpp
    ui/ui_false_start.cpp
    ui/ui_market.cpp
    ui/ui_records.cpp
    ui/ui_photo.cpp
    ui/ui_settings.cpp
    ui/ui_simulator.cpp
    ui/ui_tiles.cpp
    ui/hud_art.cpp
    ui/hud_gauges.cpp
    ui/ui_hud_editor.cpp
    ui/ui_online.cpp
    ui/face_off.cpp
    ui/title_screen.cpp
    ui/ui_style.cpp
    core/net_socket.cpp
    core/net_race.cpp
    core/relay_link.cpp
    core/background.cpp
    core/race_list.cpp
    physics/car_news.cpp
    ui/ui_setup_screens.cpp
    ui/ui_tuning.cpp
    ui/ui_help.cpp
    ui/ui_widgets.cpp
    ui/color_picker.cpp
    ui/vinyl_editor.cpp
)

add_executable(drag_racing ${DRAG_SOURCES})

target_include_directories(drag_racing PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/physics"
    "${CMAKE_CURRENT_SOURCE_DIR}/audio"
    "${CMAKE_CURRENT_SOURCE_DIR}/render"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
)

if(EXISTS "${NLOHMANN_LOCAL_INC}/nlohmann/json.hpp")
    target_include_directories(drag_racing PRIVATE "${NLOHMANN_LOCAL_INC}")
elseif(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(drag_racing PRIVATE nlohmann_json::nlohmann_json)
endif()

target_link_libraries(drag_racing PRIVATE raylib)

if(MSVC)
    target_compile_options(drag_racing PRIVATE /W4 /utf-8)
else()
    target_compile_options(drag_racing PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(drag_racing PRIVATE winmm gdi32 opengl32 ws2_32 winhttp)
    if(MINGW)
        # Bundle MinGW runtime statically so drag_racing.exe runs standalone on Windows
        target_link_options(drag_racing PRIVATE -static -static-libgcc -static-libstdc++)
        # The game icon, and no console window behind the game
        target_sources(drag_racing PRIVATE windows/drag_racing.rc)
        set_target_properties(drag_racing PROPERTIES WIN32_EXECUTABLE ON)
    endif()
endif()

# Online races on Linux, where the game is developed: the other systems bring what they need
if(UNIX)
    find_package(CURL QUIET)
    find_package(Threads REQUIRED)
    target_link_libraries(drag_racing PRIVATE Threads::Threads)
    if(CURL_FOUND)
        target_compile_definitions(drag_racing PRIVATE APEX_CURL)
        target_link_libraries(drag_racing PRIVATE CURL::libcurl)
    endif()
endif()

# Copy data/ next to the built executable for convenient direct execution
add_custom_command(TARGET drag_racing POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/data"
        "$<TARGET_FILE_DIR:drag_racing>/data"
)
