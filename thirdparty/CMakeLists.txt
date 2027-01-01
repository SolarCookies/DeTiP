# The third party libraries native code may use (README.md here), each as a target of its own.

# xxHash, header only: every function inlined where it is used, so no symbol meets another copy.
add_library(detip_native_xxhash INTERFACE)
target_include_directories(detip_native_xxhash SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/xxhash")
target_compile_definitions(detip_native_xxhash INTERFACE XXH_INLINE_ALL)

# miniz, for zlib streams.
add_library(detip_native_miniz STATIC miniz/miniz.c miniz/miniz.h)
target_include_directories(detip_native_miniz SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/miniz")
target_compile_definitions(detip_native_miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES=1)
target_compile_options(detip_native_miniz PRIVATE -w)

# nlohmann json, header only, included as <nlohmann/json.hpp>.
add_library(detip_native_json INTERFACE)
target_include_directories(detip_native_json SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/json")

# stb_image 2.29 and stb_image_write 1.16 (Sean Barrett's single headers), JPEG and PNG only and without stdio: the camera
# tool's photos are JPEG as on the console (game/render/render_photo.cpp). Their code is built once, in stb_image.c;
# included as <stb_image.h> and <stb_image_write.h>.
add_library(detip_native_stb_image STATIC stb/stb_image.c)
target_include_directories(detip_native_stb_image SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/stb")
target_compile_definitions(detip_native_stb_image PUBLIC STBI_NO_STDIO STBI_WRITE_NO_STDIO)
target_compile_options(detip_native_stb_image PRIVATE -w)

# SDL3, the platform layer's base (platform) and the renderer's graphics API (render/rhi/sdlgpu, SDL
# GPU), built from its release source as a static library and nothing else: no shared library, no test library, no
# tests, no examples, no install rules. Its 2D renderer, camera and tray parts are left out. One local change to its
# Direct3D 12 GPU backend is applied to the source here and kept as SDL3/local_changes.patch (docs/native_rhi.md).
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_UNINSTALL OFF CACHE BOOL "" FORCE)
set(SDL_GPU ON CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
if(IOS)
    set(SDL_HIDAPI OFF CACHE BOOL "" FORCE)  # it asks for Bluetooth itself; the system's own controller support knows the usual ones
endif()
add_subdirectory(SDL3 EXCLUDE_FROM_ALL)
target_compile_options(SDL3-static PRIVATE -w)
add_library(detip_native_sdl3 INTERFACE)
target_link_libraries(detip_native_sdl3 INTERFACE SDL3::SDL3-static)

# The DirectX Shader Compiler 1.8.2407 (the release of 2024-07-31): dxc.exe compiles the renderer's HLSL to DXIL and
# SPIR-V at build time (render/shaders), finding dxil.dll beside it to sign the DXIL. dxcompiler.dll and inc/ are
# there for compiling at run time later (mods' graph materials). The copy here runs on Windows; a build on another
# system names its own DXC in DETIP_DXC (build.sh fetches the same release's Linux build).
if(CMAKE_HOST_WIN32)
    set(DETIP_DXC "${CMAKE_CURRENT_SOURCE_DIR}/dxc/bin/x64/dxc.exe" CACHE FILEPATH "The DirectX Shader Compiler the shader build runs")
else()
    find_program(DETIP_DXC dxc DOC "The DirectX Shader Compiler the shader build runs")
endif()
set(DETIP_DXC_RUNTIME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dxc/bin/x64" CACHE INTERNAL "")

# SPIRV-Cross (the Khronos group's SPIR-V reflection and translator): the shader build's own tool reads each shader's
# resources from its SPIR-V and writes Metal Shading Language and GLSL from it (render/tools/shader_tool.cpp). Only the
# reflection core, GLSL and MSL sources are here. Built when that tool is, not in a cross build, which runs the host's.
add_library(detip_native_spirv_cross STATIC EXCLUDE_FROM_ALL SPIRV-Cross/spirv_cfg.cpp SPIRV-Cross/spirv_cross.cpp SPIRV-Cross/spirv_cross_parsed_ir.cpp SPIRV-Cross/spirv_glsl.cpp SPIRV-Cross/spirv_msl.cpp SPIRV-Cross/spirv_parser.cpp)
target_include_directories(detip_native_spirv_cross SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/SPIRV-Cross")
target_compile_options(detip_native_spirv_cross PRIVATE -w)

# The Khronos group's OpenGL headers (glcorearb.h and khrplatform.h): the declarations the renderer's OpenGL backend
# (render/rhi/gl) loads its functions by. Headers only; the functions come from the driver at run time.
add_library(detip_native_khronos INTERFACE)
target_include_directories(detip_native_khronos SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/khronos")

# Dear ImGui 1.93.1: the game's UI and the tools' windows, drawn by render's overlay, with its SDL3 platform
# backend for platform's input bridge (platform_imgui.cpp). Built as it ships, with ImGui's own demo window for
# the tools.
add_library(detip_native_imgui STATIC imgui/imgui.cpp imgui/imgui_demo.cpp imgui/imgui_draw.cpp imgui/imgui_tables.cpp imgui/imgui_widgets.cpp)
target_include_directories(detip_native_imgui SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/imgui")
target_compile_options(detip_native_imgui PRIVATE -w)
if(NINTENDO_SWITCH)
    # Its way to open a link starts another program, which the console has none of.
    target_compile_definitions(detip_native_imgui PUBLIC IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
endif()
add_library(detip_native_imgui_sdl3 STATIC imgui/backends/imgui_impl_sdl3.cpp)
target_include_directories(detip_native_imgui_sdl3 SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends")
target_link_libraries(detip_native_imgui_sdl3 PUBLIC detip_native_imgui PRIVATE detip_native_sdl3)
target_compile_options(detip_native_imgui_sdl3 PRIVATE -w)

# Tracy 0.15.0, the profiler's client (core/profile.h, docs/native_profiling.md): built only with DETIP_PROFILE on, as one
# translation unit (public/TracyClient.cpp), on demand (the program runs at full speed and records nothing until a
# Tracy viewer or tracy-capture connects). Its headers are included as <tracy/Tracy.hpp>.
if(DETIP_PROFILE)
    add_library(detip_native_tracy STATIC tracy/public/TracyClient.cpp)
    target_include_directories(detip_native_tracy SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/tracy/public")
    target_compile_definitions(detip_native_tracy PUBLIC TRACY_ENABLE TRACY_ON_DEMAND)
    target_compile_options(detip_native_tracy PRIVATE -w)
    if(WIN32)
        target_link_libraries(detip_native_tracy PUBLIC ws2_32 dbghelp advapi32 user32)
    endif()
endif()

# The XMA decoder (README.md here): a library under the LGPL that only install links.
add_subdirectory(xma)

# Lua 5.4.8, the mods' scripts (fabric/lua). Built as C++, so its errors are exceptions and unwind the C++ frames
# they cross. Its string hash starts from one seed instead of an address and the time, so a table's `pairs` goes in the
# same order in every run, which a replay needs. Neither the standalone interpreter nor the compiler is here.
file(GLOB DETIP_NATIVE_LUA_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lua/src/*.c")
set_source_files_properties(${DETIP_NATIVE_LUA_SOURCES} PROPERTIES LANGUAGE CXX)
add_library(detip_native_lua STATIC ${DETIP_NATIVE_LUA_SOURCES})
target_include_directories(detip_native_lua SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/lua/src")
target_compile_options(detip_native_lua PRIVATE -w "-Dluai_makeseed(L)=0x5EEDu")
if(IOS)
    target_compile_definitions(detip_native_lua PRIVATE LUA_USE_IOS)  # no system(), which iOS does not have
endif()
if(NINTENDO_SWITCH)
    target_compile_options(detip_native_lua PUBLIC -include climits)  # devkitA64's limits.h leaves long long's limits out of C++
endif()

# toml++ 3.4.0, header only, included as <toml++/toml.hpp>: the mods' mod.toml (fabric/mods.cpp).
add_library(detip_native_tomlplusplus INTERFACE)
target_include_directories(detip_native_tomlplusplus SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/tomlplusplus")
