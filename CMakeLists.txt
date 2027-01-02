# DeTiP native: the native program, a project of its own (docs/detip_native.md, The native program). It shares no
# file, header or library with the old game: everything it builds is under this folder, and the only third party code
# it uses is in thirdparty/ (see thirdparty/README.md). Configure it with its own presets (CMakePresets.json here).

cmake_minimum_required(VERSION 3.25)
project(detip_native CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# What the Windows build has by itself and other systems' compilers do not: a plain char with a sign, values read through other
# types as the game's own compiler let it, and a product and a sum rounded each on its own (the Switch's are in cmake/switch.cmake).
if(ANDROID OR LINUX OR APPLE)
    add_compile_options(-fsigned-char -fno-strict-aliasing -ffp-contract=off)
endif()

# 64: Ptr<T> is a plain T* and allocation is plain C++ (the default). 32: every struct keeps the guest's layout, a check
# mode for comparing with stage 1 (core/native_ptr.h).
set(DETIP_NATIVE_POINTER_BITS 64 CACHE STRING "Pointer width of native structs: 64 or 32")
set_property(CACHE DETIP_NATIVE_POINTER_BITS PROPERTY STRINGS 64 32)
if(NOT DETIP_NATIVE_POINTER_BITS MATCHES "^(32|64)$")
    message(FATAL_ERROR "DETIP_NATIVE_POINTER_BITS must be 32 or 64, not ${DETIP_NATIVE_POINTER_BITS}")
endif()

# On: the profiler's zones (core/profile.h) are Tracy's, the client built in and listening once the program runs
# (docs/native_profiling.md). Off (the default): the zones are empty and no Tracy code is built in. The preset
# win-amd64-profile is a release build with it on.
option(DETIP_PROFILE "Build the Tracy profiler's zones into the native program" OFF)

# On: the programs that run on a PC beside the game, the installer's own (install) and the self tests (tests). A build for another
# machine than the one that builds, such as the Switch's (docs/native_switch.md), leaves them out.
if(CMAKE_CROSSCOMPILING)
    set(detip_pc_tools_default OFF)
else()
    set(detip_pc_tools_default ON)
endif()
option(DETIP_RECORD_RUNS "Record every run for its checkpoints and replays unless --record says otherwise; off in the builds made for players" ON)
option(DETIP_PC_TOOLS "Build the installer's own program and the self tests" ${detip_pc_tools_default})
# A phone, a tablet or a console (platform::IsWithoutDesktop): the launcher runs the installer inside the game, as such a system lets
# a program start no other, and is laid out for a small screen. On a PC it can be turned on to look at that launcher.
option(DETIP_WITHOUT_DESKTOP "Build for a phone, a tablet or a console" ${CMAKE_CROSSCOMPILING})
set(DETIP_LOCAL_VERSION "0.1")  # what DETIP_VERSION is unless the build is told, as a release's is from its tag
set(DETIP_VERSION "${DETIP_LOCAL_VERSION}" CACHE STRING "The version shown to the player and written into the Mac's app bundle")
# The name the leaderboards' server knows this build by: "DeTiP 0.2.1" for a release, "DeTiP dev" for any other build. The server
# refuses scores from releases older than its newest, and takes a dev build's from its admins alone, so a local build must not name a release.
set(DETIP_BUILD_NAME "DeTiP dev")
string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" detip_release "${DETIP_VERSION}")
if(detip_release AND NOT DETIP_VERSION STREQUAL DETIP_LOCAL_VERSION)
    set(DETIP_BUILD_NAME "DeTiP ${detip_release}")
endif()

enable_testing()

# What every native target shares: this folder as the include root, the pointer width, C++23 with warnings on.
add_library(detip_native_options INTERFACE)
target_include_directories(detip_native_options INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(detip_native_options INTERFACE DETIP_NATIVE_POINTER_BITS=${DETIP_NATIVE_POINTER_BITS} DETIP_WITHOUT_DESKTOP=$<BOOL:${DETIP_WITHOUT_DESKTOP}>)
target_compile_options(detip_native_options INTERFACE -Wall -Wextra -Wno-unused-parameter)
if(WIN32)
    target_compile_definitions(detip_native_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
elseif(LINUX)
    # The C++ library goes into the programs: the one of an older distribution lacks what the game uses. Threads are a library of
    # their own on a system older than glibc 2.34.
    add_link_options(-static-libstdc++ -pthread)
endif()

# Before SDL's folder, which enables Objective C: enabled after that, CMake finds the compiler but has no rules for building with it.
if(APPLE)
    enable_language(OBJCXX)
endif()

add_subdirectory(thirdparty)
if(DETIP_PROFILE)
    target_compile_definitions(detip_native_options INTERFACE DETIP_PROFILE=1)
    target_link_libraries(detip_native_options INTERFACE detip_native_tracy)
endif()

# The pointer and allocation layer every module is built on.
add_library(detip_native_core STATIC
    core/big_endian.h
    core/byte_text.h
    core/frame_stats.cpp
    core/frame_stats.h
    core/native.h
    core/native_alloc.h
    core/native_libm.h
    core/native_arena.cpp
    core/native_pointer_debug.h
    core/native_ptr.cpp
    core/native_ptr.h
    core/part_offset.h
    core/profile.h
    core/program_folder.h
    core/quick_exit.h
)
target_link_libraries(detip_native_core PUBLIC detip_native_options)

# The installed textures (DDS) decoded for the mods' windows (game/modding/ui/ui_textures.h), by the installer's own reader.
add_library(detip_native_dds STATIC
    install/dds.cpp
    install/dds.h
    install/png.cpp
    install/png.h
    install/texture_png.cpp
    install/texture_png.h
)
target_link_libraries(detip_native_dds PUBLIC detip_native_options PRIVATE detip_native_miniz)

# Every converted module. It compiles on its own but is not linked into a program yet: the functions in each module's
# _pending.h have no native version so far.
file(GLOB_RECURSE DETIP_NATIVE_GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/anim/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/anim/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/game/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/game/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/math/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/math/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/ml/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ml/*.h"
)
add_library(detip_native_game STATIC ${DETIP_NATIVE_GAME_SOURCES})
target_compile_definitions(detip_native_game PRIVATE DETIP_RECORD_RUNS=$<BOOL:${DETIP_RECORD_RUNS}>)  # replay_main.cpp
# The game's render device (game/render) stands on the renderer, so the game links it.
target_link_libraries(detip_native_game PUBLIC detip_native_core PRIVATE detip_render detip_native_fabric detip_native_fabric_ui detip_native_dds detip_native_miniz detip_native_json detip_native_stb_image)

# The platform layer (docs/detip_native.md, The platform layer): window, input, audio, files, threads, time, logging,
# the offline online stubs and the console's system calls the game makes (platform_win32), on SDL3. Its headers name no
# SDL type, so SDL stays private to it.
add_library(detip_native_platform STATIC
    platform/platform.cpp
    platform/platform.h
    platform/platform_audio.cpp
    platform/platform_audio.h
    platform/platform_camera.cpp
    platform/platform_camera.h
    platform/platform_crash.h
    platform/platform_device.cpp
    platform/platform_device.h
    platform/platform_dialog.cpp
    platform/platform_dialog.h
    platform/platform_files.cpp
    platform/platform_files.h
    platform/platform_frame_load.cpp
    platform/platform_frame_load.h
    platform/platform_guide.cpp
    platform/platform_guide.h
    platform/platform_hardware.cpp
    platform/platform_hardware.h
    platform/platform_imgui.cpp
    platform/platform_imgui.h
    platform/platform_input.cpp
    platform/platform_input.h
    platform/platform_input_bindings.cpp
    platform/platform_input_bindings.h
    platform/platform_input_guide_buttons.h
    platform/platform_input_keystroke.cpp
    platform/platform_input_script.cpp
    platform/platform_input_script.h
    platform/platform_internal.h
    platform/platform_log.cpp
    platform/platform_log.h
    platform/platform_memory.cpp
    platform/platform_memory.h
    platform/platform_movie.h
    platform/platform_online.cpp
    platform/platform_online.h
    platform/platform_process.cpp
    platform/platform_process.h
    platform/platform_save_file.cpp
    platform/platform_save_file.h
    platform/platform_save_move.cpp
    platform/platform_save_move.h
    platform/platform_sound_file.cpp
    platform/platform_sound_file.h
    platform/platform_thread.cpp
    platform/platform_thread.h
    platform/platform_time.cpp
    platform/platform_touch.cpp
    platform/platform_touch.h
    platform/platform_time.h
    platform/platform_win32.h
    platform/platform_win32_content.cpp
    platform/platform_win32_files.cpp
    platform/platform_win32_handles.cpp
    platform/platform_win32_internal.h
    platform/platform_win32_movie.cpp
    platform/platform_win32_system.cpp
    platform/platform_window.cpp
    platform/platform_window.h
)
target_link_libraries(detip_native_platform PUBLIC detip_native_core detip_native_imgui PRIVATE detip_native_sdl3 detip_native_imgui_sdl3)
# Xbox Live, System Link and the guide's on-screen keyboard (platform_guide.h) from RexLiveless, a submodule of the
# repository, which builds its native host when the project has no rexglue. Without the submodule checked out there is
# no online play and no keyboard: the game takes its default text as typed.
set(DETIP_NATIVE_REXLIVELESS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/RexLiveless")
if(EXISTS "${DETIP_NATIVE_REXLIVELESS_DIR}/include/rexglue_guide/native.h")
    include("${DETIP_NATIVE_REXLIVELESS_DIR}/CMakeLists.txt")
    rexglue_guide_attach(detip_native_platform)
    target_compile_definitions(detip_native_platform PRIVATE DETIP_NATIVE_REXLIVELESS=1 "DETIP_BUILD_NAME=\"${DETIP_BUILD_NAME}\"")
else()
    message(STATUS "RexLiveless is not checked out (git submodule update --init thirdparty/RexLiveless): no online play")
endif()
# The movie decoder's backend (platform_movie.h): Media Foundation on Windows, part of the system; an FFmpeg of the game's own on
# Linux and on a Mac; none elsewhere yet.
include(cmake/ffmpeg.cmake)
if(WIN32)
    target_sources(detip_native_platform PRIVATE platform/platform_movie_mf.cpp)
    target_link_libraries(detip_native_platform PRIVATE mfplat mfreadwrite mfuuid shlwapi ole32)
elseif(TARGET detip_ffmpeg)
    target_sources(detip_native_platform PRIVATE platform/platform_movie_ffmpeg.cpp)
    target_link_libraries(detip_native_platform PRIVATE detip_ffmpeg)
else()
    target_sources(detip_native_platform PRIVATE platform/platform_movie_none.cpp)
endif()
# The crash reports' backend (platform_crash.h): DbgHelp's minidumps and symbols on Windows, a text report on the Switch;
# and on Linux; none elsewhere yet.
if(WIN32)
    target_sources(detip_native_platform PRIVATE platform/platform_crash_win32.cpp)
    target_link_libraries(detip_native_platform PRIVATE dbghelp)
elseif(NINTENDO_SWITCH)
    target_sources(detip_native_platform PRIVATE platform/platform_crash_switch.cpp)
elseif(LINUX)
    target_sources(detip_native_platform PRIVATE platform/platform_crash_linux.cpp)
else()
    target_sources(detip_native_platform PRIVATE platform/platform_crash_none.cpp)
endif()

# The Switch's threads, aborts, renames and file permissions (platform_switch.cpp): every such call of the program goes through ours.
# And the files packed into the .nro.
if(NINTENDO_SWITCH)
    target_sources(detip_native_platform PRIVATE platform/platform_switch.cpp platform/platform_switch.h platform/platform_switch_keyboard.cpp)
    target_link_options(detip_native_platform INTERFACE "LINKER:--wrap=pthread_create" "LINKER:--wrap=pthread_detach" "LINKER:--wrap=abort" "LINKER:--wrap=rename" "LINKER:--wrap=fchmod")
endif()

# iOS' file picker, which the system offers in Objective C alone.
if(IOS)
    target_sources(detip_native_platform PRIVATE platform/platform_ios.h platform/platform_ios.mm)
    set_source_files_properties(platform/platform_ios.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(detip_native_platform PRIVATE "-framework UIKit" "-framework UniformTypeIdentifiers")
endif()

# Where the app's files are on Android, and what its package holds unpacked there (platform_android.cpp).
if(ANDROID)
    target_sources(detip_native_platform PRIVATE platform/platform_android.cpp platform/platform_android.h)
    target_link_libraries(detip_native_platform PRIVATE log)
endif()

# The graphics adapter the hardware profile names (platform_hardware.cpp, the garden budget's default type): DXGI on
# Windows, part of the system.
if(WIN32)
    target_link_libraries(detip_native_platform PRIVATE dxgi)
endif()

add_subdirectory(assets)
add_subdirectory(cue)
add_subdirectory(fabric)
add_subdirectory(render)
add_subdirectory(ui)
add_subdirectory(install)
if(DETIP_PC_TOOLS)
    add_subdirectory(tests)
endif()

# The native program (docs/detip_native.md): the game's modules linked with the UI runtime, the platform layer, the
# renderer and the cue engine behind app/main.cpp. app/stubs holds the generated link stubs (tools/detip/native_stubs.py): a logging
# placeholder for every function the program calls that has no native version yet.
file(GLOB DETIP_NATIVE_STUB_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/app/stubs/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/app/stubs/*.h")
set(DETIP_NATIVE_PROGRAM_SOURCES app/main.cpp app/app_options.cpp ${DETIP_NATIVE_STUB_SOURCES})
if(ANDROID)
    add_library(detip_native SHARED ${DETIP_NATIVE_PROGRAM_SOURCES})  # an app's native code is a library, its main called by SDL's activity
else()
    add_executable(detip_native ${DETIP_NATIVE_PROGRAM_SOURCES})
endif()
target_link_libraries(detip_native PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
# The launcher (docs/native_launcher.md): the window before the game, which installs the game's files with the installer's program or
# with the installer itself.
file(GLOB DETIP_NATIVE_LAUNCHER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/app/launcher/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/app/launcher/*.h")
if(DETIP_WITHOUT_DESKTOP)
    list(FILTER DETIP_NATIVE_LAUNCHER_SOURCES EXCLUDE REGEX "launcher_installer_process\\.cpp$")
    target_link_libraries(detip_native PRIVATE detip_native_install)
else()
    list(FILTER DETIP_NATIVE_LAUNCHER_SOURCES EXCLUDE REGEX "launcher_installer_thread\\.cpp$")
endif()
target_sources(detip_native PRIVATE ${DETIP_NATIVE_LAUNCHER_SOURCES})
target_compile_definitions(detip_native PRIVATE "DETIP_VERSION=\"${DETIP_VERSION}\"")
target_link_libraries(detip_native PRIVATE detip_native_stb_image)
file(GLOB DETIP_NATIVE_LAUNCHER_DATA CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/launcher/*")
foreach(file ${DETIP_NATIVE_LAUNCHER_DATA})
    get_filename_component(file_name "${file}" NAME)
    configure_file("${file}" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/launcher/${file_name}" COPYONLY)
endforeach()
if(WIN32)
    target_sources(detip_native PRIVATE app/windows/detip.rc)  # its icon
    target_link_options(detip_native PRIVATE "LINKER:/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/app/windows/detip.manifest")  # joined to the linker's own
endif()
# The program's own data beside it (data): the garden budget's cost table (docs/native_budget.md 6.1) and its
# texts of its own (10.4).
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/data/budget/budget_costs.json" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/budget_costs.json" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/data/loc/detip_englishus.json" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/loc/detip_englishus.json" COPYONLY)
# Its own pictures on the game's menus (game/ui/ui_own_textures.h).
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/data/ui/quit_to_desktop.png" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/ui/quit_to_desktop.png" COPYONLY)
# The pipelines the test routes draw (render/rhi/rhi_pipelines.h), so a PC's first run has the pipeline workers make
# them before they are drawn; remade by running the routes (docs/native_rhi.md, pipeline workers).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/data/render/pipelines.bin")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/data/render/pipelines.bin" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/pipelines.bin" COPYONLY)
endif()
# The settings comparison's reference pictures (game/settings/settings_refs.h), beside the program in data/settings_refs.
file(GLOB DETIP_NATIVE_SETTINGS_REFS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/settings_refs/*.jpg")
foreach(ref ${DETIP_NATIVE_SETTINGS_REFS})
    get_filename_component(ref_name "${ref}" NAME)
    configure_file("${ref}" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/settings_refs/${ref_name}" COPYONLY)
endforeach()
if(ANDROID)
    include(cmake/android_apk.cmake)
    detip_android_apk(detip_native PACKAGE com.detip.game VERSION_CODE 1 VERSION_NAME "${DETIP_VERSION}")
endif()
if(NINTENDO_SWITCH)
    detip_switch_nro(detip_native NAME "DeTiP" AUTHOR "DeTiP" VERSION "${DETIP_VERSION}" ICON "${CMAKE_CURRENT_SOURCE_DIR}/app/switch/icon.jpg")
endif()
if(WIN32)
    target_link_options(detip_native PRIVATE "LINKER:/errorlimit:0" "LINKER:/MAP")  # every unresolved symbol at once; a map of the functions for crash addresses
elseif(LINUX)
    target_link_options(detip_native PRIVATE -rdynamic)  # the functions' names for the crash reports (platform_crash_linux.cpp)
endif()
if(DETIP_PC_TOOLS OR IOS)
    include(cmake/package.cmake)
endif()
