# The OpenGL backend (docs/native_rhi.md 7): the compatibility renderer, OpenGL 4.3 core or, with features turned off,
# OpenGL 3.3 core, for graphics cards without Vulkan or Direct3D 12. Included by render/CMakeLists.txt when
# DETIP_RHI_BACKENDS lists gl; it adds its sources to the renderer and the GLSL the shader tool writes for it. Its context
# comes from SDL and its functions from the driver (gl_loader.h), declared by Khronos's headers.
target_sources(detip_render PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/gl_context.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/gl_context.h"
    "${CMAKE_CURRENT_LIST_DIR}/gl_convert.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/gl_convert.h"
    "${CMAKE_CURRENT_LIST_DIR}/gl_device.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/gl_loader.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/gl_loader.h"
)
target_link_libraries(detip_render PUBLIC detip_native_sdl3 detip_native_khronos)

# GLSL 4.30 and 3.30 for the two tiers, and ES 3.10 and 3.00 written alongside for the phones' contexts to come.
list(APPEND DETIP_RHI_SHADER_FORMATS glsl)
