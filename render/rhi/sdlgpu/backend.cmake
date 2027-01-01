# The SDL GPU backend (docs/native_rhi.md): SDL3's GPU API, Direct3D 12 or Vulkan on Windows, Vulkan on Linux and
# Android, Metal on macOS and iOS. Included by render/CMakeLists.txt when DETIP_RHI_BACKENDS lists sdlgpu; it adds
# its sources to the renderer and the shader formats its drivers load.
target_sources(detip_render PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/sdlgpu_convert.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/sdlgpu_convert.h"
    "${CMAKE_CURRENT_LIST_DIR}/sdlgpu_device.cpp"
)
target_link_libraries(detip_render PUBLIC detip_native_sdl3)

# DXIL for Direct3D 12 on Windows, SPIR-V for Vulkan everywhere, MSL for Metal on Apple's systems.
if(WIN32)
    list(APPEND DETIP_RHI_SHADER_FORMATS dxil spv)
elseif(APPLE)
    list(APPEND DETIP_RHI_SHADER_FORMATS msl)
else()
    list(APPEND DETIP_RHI_SHADER_FORMATS spv)
endif()
