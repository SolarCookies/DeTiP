# The deko3d backend (docs/native_rhi.md 7.5): Switch homebrew, on the console's own graphics library from devkitPro.
# Included by render/CMakeLists.txt when DETIP_RHI_BACKENDS lists deko3d; it adds its sources to the renderer, the
# library, and the shader format its shaders come in: DKSH, which uam (devkitPro's shader compiler, a tool of the machine
# that builds) makes out of the GLSL the shader tool writes for it (render/CMakeLists.txt, detip_render_shader).
if(NOT NINTENDO_SWITCH)
    message(FATAL_ERROR "The deko3d backend builds for the Switch only (cmake/switch.cmake, the preset switch-release)")
endif()

target_sources(detip_render PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_commands.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_commands.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_convert.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_convert.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_descriptors.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_descriptors.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_device.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_frame.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_frame.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_memory.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_memory.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_resources.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_resources.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_shaders.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_shaders.h"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_swapchain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/deko3d_swapchain.h"
)

# deko3d in front of libnx, which it stands on. A debug build takes the checking library, which reports every misuse to
# the renderer's log (deko3d_device.cpp, OnDebug).
target_include_directories(detip_render SYSTEM PRIVATE "${DETIP_DEVKITPRO}/libnx/include")
target_link_libraries(detip_render PUBLIC detip_native_sdl3 $<IF:$<CONFIG:Debug>,deko3dd,deko3d> nx)

find_program(DETIP_UAM uam HINTS "${DETIP_DEVKITPRO}/tools/bin" DOC "uam, devkitPro's shader compiler for deko3d")
if(NOT DETIP_UAM)
    message(FATAL_ERROR "The deko3d backend needs uam (devkitPro's package uam) in ${DETIP_DEVKITPRO}/tools/bin; name it in DETIP_UAM")
endif()
list(APPEND DETIP_RHI_SHADER_FORMATS dksh)
