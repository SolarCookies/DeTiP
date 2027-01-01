# The renderer (README.md here, docs/native_renderer.md) as a static library on the render hardware interface
# (docs/native_rhi.md) with its backend modules, its shaders compiled from HLSL into each format the backends load, and
# the smoke test program.

# The backend modules: folders of rhi/ each with a backend.cmake, in the order the device tries them at start
# (rhi/rhi_backend.h). SDL GPU (Vulkan, Direct3D 12, Metal) first; OpenGL (4.3, then 3.3) as the fallback on the desktop
# systems. A platform's build drops a backend by leaving it out of the list. Switch homebrew has deko3d alone.
if(NINTENDO_SWITCH)
    set(detip_rhi_default_backends deko3d)
elseif(ANDROID OR IOS)
    set(detip_rhi_default_backends sdlgpu)  # the OpenGL backend makes desktop contexts only so far
else()
    set(detip_rhi_default_backends sdlgpu gl)
endif()
set(DETIP_RHI_BACKENDS "${detip_rhi_default_backends}" CACHE STRING "The render hardware interface backends, in fallback order: folders of render/rhi holding a backend.cmake")
if(NOT DETIP_RHI_BACKENDS)
    message(FATAL_ERROR "DETIP_RHI_BACKENDS names no backend")
endif()
foreach(backend IN LISTS DETIP_RHI_BACKENDS)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/rhi/${backend}/backend.cmake")
        message(FATAL_ERROR "DETIP_RHI_BACKENDS lists ${backend}, but render/rhi/${backend}/backend.cmake does not exist")
    endif()
endforeach()

set(DETIP_RENDER_SHADER_OUT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/shaders")
# SMAA's reference shader (thirdparty/smaa), which render_smaa.hlsl includes.
set(DETIP_RENDER_SMAA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../thirdparty/smaa")

# The shader build's tool (tools/shader_tool.cpp): each entry's resources from its SPIR-V, its MSL and its GLSL, for
# OpenGL and for uam. It runs on the machine that builds, so a cross build names a host build of it in DETIP_SHADER_TOOL.
# Shaders made by another machine (the shaders folder of its bin) are copied and nothing is compiled: a Mac, which has no release of
# DXC, takes those a Linux build made with DETIP_EXTRA_SHADER_FORMATS=msl.
set(DETIP_SHADER_FOLDER "" CACHE PATH "Shaders already made, copied in place of compiling them")
set(DETIP_EXTRA_SHADER_FORMATS "" CACHE STRING "Shader formats to make besides those this build's backends load")
if(DETIP_SHADER_FOLDER)
    if(NOT EXISTS "${DETIP_SHADER_FOLDER}/ModelVS.meta")
        message(FATAL_ERROR "DETIP_SHADER_FOLDER (${DETIP_SHADER_FOLDER}) holds no shaders")
    endif()
elseif(CMAKE_CROSSCOMPILING)
    set(DETIP_SHADER_TOOL "" CACHE FILEPATH "detip_shader_tool built for the machine that builds")
    if(NOT DETIP_SHADER_TOOL)
        message(FATAL_ERROR "A cross build needs DETIP_SHADER_TOOL: detip_shader_tool built for the build machine")
    endif()
    set(shader_tool "${DETIP_SHADER_TOOL}")
    set(shader_tool_dependency "${DETIP_SHADER_TOOL}")  # the file: a newer tool makes the shaders again
else()
    add_executable(detip_shader_tool tools/shader_tool.cpp)
    target_link_libraries(detip_shader_tool PRIVATE detip_native_spirv_cross)
    set(shader_tool $<TARGET_FILE:detip_shader_tool>)
    set(shader_tool_dependency detip_shader_tool)
endif()

add_library(detip_render STATIC
    render_frame.h
    render_log.cpp
    render_log.h
    render_matrix.cpp
    render_matrix.h
    render_surface.h
    render_types.h
    renderer.cpp
    renderer.h
    deferred/deferred_debug_view.cpp
    deferred/deferred_debug_view.h
    deferred/deferred_light_memory.cpp
    deferred/deferred_light_memory.h
    deferred/deferred_lighting.cpp
    deferred/deferred_lighting.h
    deferred/deferred_pass_view.h
    device/device_work.h
    device/device_work_frame.cpp
    effects/effect_work.h
    effects/effect_work_frame.cpp
    effects/effect_work_rays.cpp
    frame/frame_bindings.cpp
    frame/frame_bindings.h
    frame/frame_cache.h
    frame/frame_context.cpp
    frame/frame_context.h
    frame/frame_core.cpp
    frame/frame_core.h
    frame/frame_depth_resolve.cpp
    frame/frame_depth_resolve.h
    frame/frame_fade_smooth.cpp
    frame/frame_fade_smooth.h
    frame/frame_present.cpp
    frame/frame_present.h
    frame/frame_quads.cpp
    frame/frame_quads.h
    frame/frame_rect_clear.cpp
    frame/frame_rect_clear.h
    frame/frame_rect_work.cpp
    frame/frame_rect_work.h
    frame/frame_view_work.cpp
    frame/frame_view_work.h
    frame/frame_script.cpp
    frame/frame_script.h
    frame/frame_shaders.cpp
    frame/frame_shaders.h
    frame/frame_states.cpp
    frame/frame_states.h
    frame/frame_target.cpp
    frame/frame_target.h
    frame/frame_targets.cpp
    frame/frame_targets.h
    frame/frame_textures.cpp
    frame/frame_textures.h
    models/model_buffers.cpp
    models/model_buffers.h
    models/model_materials.cpp
    models/model_materials.h
    models/model_vertex.cpp
    models/model_vertex.h
    models/model_constants.cpp
    models/model_fur_physics.cpp
    models/model_fur_physics.h
    models/model_constants.h
    models/glow_rule.h
    models/coat_look.h
    models/model_coats.cpp
    models/model_coats.h
    models/model_patterns.cpp
    models/model_patterns.h
    models/pattern_look.h
    models/model_work.h
    models/model_work_frame.cpp
    models/model_work_rays.cpp
    overlay/overlay.cpp
    overlay/overlay.h
    post/dof_work.h
    post/dof_work_frame.cpp
    post/post_work.h
    post/post_smaa.cpp
    post/post_work_frame.cpp
    race/race_work.h
    race/race_work_frame.cpp
    raytracing/ray_bounce.cpp
    raytracing/ray_bounce.h
    raytracing/ray_direct.cpp
    raytracing/ray_direct.h
    raytracing/ray_emitters.cpp
    raytracing/ray_emitters.h
    raytracing/ray_lighting.cpp
    raytracing/ray_lighting.h
    raytracing/ray_reflections.cpp
    raytracing/ray_reflections.h
    raytracing/ray_scene.cpp
    raytracing/ray_scene.h
    raytracing/ray_texture_array.cpp
    raytracing/ray_texture_array.h
    rhi/block_transcode.cpp
    rhi/block_transcode.h
    rhi/rhi.cpp
    rhi/rhi.h
    rhi/rhi_backend.h
    rhi/rhi_pipelines.cpp
    rhi/rhi_pipelines.h
    rhi/shader_files.cpp
    rhi/shader_files.h
    terrain/ground_emitters.cpp
    terrain/ground_emitters.h
    terrain/ground_surfaces.h
    terrain/ground_surfaces_frame.cpp
    terrain/ground_surfaces_frame.h
    terrain/terrain_visible.cpp
    terrain/terrain_visible.h
    terrain/terrain_work.h
    terrain/terrain_work_frame.cpp
    terrain/terrain_work_rays.cpp
    weather/weather_work.h
    weather/weather_work_frame.cpp
    textures/dds_image.cpp
    textures/dds_image.h
    textures/install_csv.cpp
    textures/install_csv.h
    textures/installed_textures.cpp
    textures/installed_textures.h
    textures/pattern_pictures.cpp
    textures/pattern_pictures.h
    textures/pattern_textures.cpp
    textures/pattern_textures.h
    textures/render_textures.cpp
    textures/render_textures.h
    textures/stream_textures.cpp
    textures/stream_textures.h
    textures/texture_alpha.cpp
    textures/texture_alpha.h
    textures/texture_binding.h
    ui/ui_draw.cpp
    ui/ui_draw.h
    ui/ui_draw_frame.cpp
    ui/ui_placement.h
)
target_link_libraries(detip_render PUBLIC detip_native_options detip_native_imgui detip_native_sdl3)  # SDL for the environment the device reads (rhi.cpp)

# Each backend adds its sources and the shader formats it loads; the list of them goes to rhi_backend_list.h.
set(DETIP_RHI_SHADER_FORMATS "")
set(DETIP_RHI_BACKEND_LIST "")
foreach(backend IN LISTS DETIP_RHI_BACKENDS)
    include("${CMAKE_CURRENT_SOURCE_DIR}/rhi/${backend}/backend.cmake")
    string(APPEND DETIP_RHI_BACKEND_LIST "X(${backend}) ")
endforeach()
list(APPEND DETIP_RHI_SHADER_FORMATS ${DETIP_EXTRA_SHADER_FORMATS})
list(REMOVE_DUPLICATES DETIP_RHI_SHADER_FORMATS)
configure_file(rhi/rhi_backend_list.h.in "${CMAKE_CURRENT_BINARY_DIR}/include/render/rhi/rhi_backend_list.h" @ONLY)
target_include_directories(detip_render PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/include")
target_sources(detip_render PRIVATE rhi/rhi_backend_list.h.in)
message(STATUS "Render backends: ${DETIP_RHI_BACKENDS}; shader formats: ${DETIP_RHI_SHADER_FORMATS}")

# Phones without clip distances in their shaders (Mali GPUs) drop the pixels beyond the game's clip planes instead
# (shaders/render_clip_planes.hlsli). One set of shaders serves every device of a build, so it is Android's as a whole.
option(DETIP_CLIP_IN_PIXEL_SHADER "Clip planes in the pixel shaders, for GPUs without clip distances" ${ANDROID})
set(DETIP_SHADER_DEFINES "")
if(DETIP_CLIP_IN_PIXEL_SHADER)
    list(APPEND DETIP_SHADER_DEFINES -D DETIP_CLIP_IN_PIXEL_SHADER)
    target_compile_definitions(detip_render PRIVATE DETIP_CLIP_IN_PIXEL_SHADER)
endif()
# Shaders made for the other kind of GPU load all the same, and then a phone draws the models torn apart.
if(DETIP_SHADER_FOLDER)
    file(STRINGS "${DETIP_SHADER_FOLDER}/ModelVS.meta" clip_distances REGEX "^clip_distances [1-9]")
    if(DETIP_CLIP_IN_PIXEL_SHADER AND clip_distances)
        message(FATAL_ERROR "The shaders in ${DETIP_SHADER_FOLDER} use clip distances: this build needs ones made with DETIP_CLIP_IN_PIXEL_SHADER=ON")
    elseif(NOT DETIP_CLIP_IN_PIXEL_SHADER AND NOT clip_distances)
        message(FATAL_ERROR "The shaders in ${DETIP_SHADER_FOLDER} clip in the pixel shaders: this build needs ones made with DETIP_CLIP_IN_PIXEL_SHADER=OFF")
    endif()
endif()

# One entry point of an HLSL file compiled into the shader folder, made when `target` builds: SPIR-V (`<entry>.spv`)
# always, as the tool reads the entry's resources from it (`<entry>.meta`), then each further format the backends load
# (DETIP_RHI_SHADER_FORMATS: `<entry>.dxil` from DXC, `<entry>.msl` and the GLSL versions `<entry>.430.glsl`,
# `<entry>.330.glsl`, `<entry>.310es.glsl` and `<entry>.300es.glsl` from the tool, `<entry>.dksh` from uam, deko3d's
# shader compiler, out of GLSL the tool writes into the build tree). The stage's register spaces come from
# DETIP_STAGE_VERTEX, DETIP_STAGE_FRAGMENT or DETIP_STAGE_COMPUTE (shaders/render_slots.hlsli). Any arguments after the
# profile are files the shader includes, which recompile it when they change.
function(detip_render_shader target source entry profile)
    if(profile MATCHES "^vs_")
        set(stage vertex)
        set(uam_stage vert)
        set(define DETIP_STAGE_VERTEX)
    elseif(profile MATCHES "^cs_")
        set(stage compute)
        set(uam_stage comp)
        set(define DETIP_STAGE_COMPUTE)
    else()
        set(stage fragment)
        set(uam_stage frag)
        set(define DETIP_STAGE_FRAGMENT)
    endif()
    set(base "${DETIP_RENDER_SHADER_OUT}/${entry}")
    set(dxc "${DETIP_DXC}" -T ${profile} -E ${entry} -HV 2021 -D ${define} ${DETIP_SHADER_DEFINES} -I "${DETIP_RENDER_SHADER_DIR}" -I "${DETIP_RENDER_SMAA_DIR}" -Wno-ignored-attributes)
    set(outputs "${base}.spv" "${base}.meta")
    set(commands COMMAND ${dxc} -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -fvk-use-dx-position-w -Fo "${base}.spv" "${source}")
    set(tool_flags "")
    set(after_tool "")
    if("dxil" IN_LIST DETIP_RHI_SHADER_FORMATS)
        list(APPEND outputs "${base}.dxil")
        list(APPEND commands COMMAND ${dxc} -Fo "${base}.dxil" "${source}")
    endif()
    if("msl" IN_LIST DETIP_RHI_SHADER_FORMATS)
        list(APPEND outputs "${base}.msl")
        list(APPEND tool_flags $<IF:$<BOOL:${IOS}>,--msl-ios,--msl>)
    endif()
    if("glsl" IN_LIST DETIP_RHI_SHADER_FORMATS)
        list(APPEND outputs "${base}.430.glsl" "${base}.330.glsl" "${base}.310es.glsl" "${base}.300es.glsl")
        list(APPEND tool_flags --glsl)
    endif()
    if("dksh" IN_LIST DETIP_RHI_SHADER_FORMATS)
        set(uam_source "${CMAKE_CURRENT_BINARY_DIR}/uam/${entry}.glsl")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/uam")
        list(APPEND outputs "${base}.dksh")
        list(APPEND tool_flags --uam "${uam_source}")
        set(after_tool COMMAND "${DETIP_UAM}" -s ${uam_stage} -o "${base}.dksh" "${uam_source}")
    endif()
    add_custom_command(
        OUTPUT ${outputs}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${DETIP_RENDER_SHADER_OUT}"
        ${commands}
        COMMAND ${shader_tool} "${base}.spv" ${stage} "${base}" ${tool_flags}
        ${after_tool}
        DEPENDS "${source}" ${ARGN} "${shader_tool_dependency}"
        COMMENT "Compiling ${entry} (${profile})"
        VERBATIM)
    target_sources(${target} PRIVATE ${outputs})
endfunction()

# A ray query entry (docs/native_sdl_raytracing.md 3.2): shader model 6.5, its SPIR-V for Vulkan 1.2 (ray queries need
# SPIR-V 1.4; the other entries stay at Vulkan 1.0), its DXIL where the build makes DXIL, and no MSL or GLSL (Metal is a
# later stage, and OpenGL and deko3d never trace). The device loads it only when it has ray queries. Compute and
# fragment entries (a fragment entry traces from the pixel it draws, docs/native_sdl_raytracing.md 16).
function(detip_render_ray_shader target source entry profile)
    set(base "${DETIP_RENDER_SHADER_OUT}/${entry}")
    if(profile MATCHES "^ps_")
        set(stage fragment)
        set(stage_flags -D DETIP_STAGE_FRAGMENT)
        set(spirv_flags -fvk-use-dx-position-w)
    else()
        set(stage compute)
        set(stage_flags -D DETIP_STAGE_COMPUTE)
        set(spirv_flags "")
    endif()
    set(dxc "${DETIP_DXC}" -T ${profile} -E ${entry} -HV 2021 ${stage_flags} ${DETIP_SHADER_DEFINES} -D DETIP_RAY_QUERIES -I "${DETIP_RENDER_SHADER_DIR}" -Wno-ignored-attributes)
    set(outputs "${base}.spv" "${base}.meta")
    set(commands COMMAND ${dxc} -spirv -fspv-target-env=vulkan1.2 -fvk-use-dx-layout ${spirv_flags} -Fo "${base}.spv" "${source}")
    if("dxil" IN_LIST DETIP_RHI_SHADER_FORMATS)
        list(APPEND outputs "${base}.dxil")
        list(APPEND commands COMMAND ${dxc} -Fo "${base}.dxil" "${source}")
    endif()
    add_custom_command(
        OUTPUT ${outputs}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${DETIP_RENDER_SHADER_OUT}"
        ${commands}
        COMMAND ${shader_tool} "${base}.spv" ${stage} "${base}"
        DEPENDS "${source}" ${ARGN} "${shader_tool_dependency}"
        COMMENT "Compiling ${entry} (${profile}, ray queries)"
        VERBATIM)
    target_sources(${target} PRIVATE ${outputs})
endfunction()

include("${CMAKE_CURRENT_SOURCE_DIR}/shaders/shaders.cmake")
file(GLOB DETIP_RENDER_SHADER_INCLUDES CONFIGURE_DEPENDS "${DETIP_RENDER_SHADER_DIR}/*.hlsli")
list(APPEND DETIP_RENDER_SHADER_INCLUDES "${DETIP_RENDER_SMAA_DIR}/SMAA.hlsl")

# The model material table (models/model_materials.h) beside the programs, in data/, until the installer writes the
# materials into the glb (docs/native_install.md 9.5).
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../data/materials/model_materials.bin" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/model_materials.bin" COPYONLY)

# A file that includes another of entries (the ground with the mods' packets) recompiles with it.
set(DETIP_RENDER_SHADER_DEPENDS_render_terrain_surfaces.hlsl "${DETIP_RENDER_SHADER_DIR}/render_terrain.hlsl")

set(entries ${DETIP_RENDER_SHADER_ENTRIES})
if(DETIP_SHADER_FOLDER)
    set(entries "")
    file(COPY "${DETIP_SHADER_FOLDER}/" DESTINATION "${DETIP_RENDER_SHADER_OUT}")
endif()
while(entries)
    list(POP_FRONT entries file entry profile)
    detip_render_shader(detip_render "${DETIP_RENDER_SHADER_DIR}/${file}" ${entry} ${profile} ${DETIP_RENDER_SHADER_INCLUDES} ${DETIP_RENDER_SHADER_DEPENDS_${file}})
endwhile()
set(entries ${DETIP_RENDER_RAY_SHADER_ENTRIES})
if(DETIP_SHADER_FOLDER)
    set(entries "")
endif()
while(entries)
    list(POP_FRONT entries file entry profile)
    detip_render_ray_shader(detip_render "${DETIP_RENDER_SHADER_DIR}/${file}" ${entry} ${profile} ${DETIP_RENDER_SHADER_INCLUDES})
endwhile()

# The shaders alone, for a machine that makes them for another.
get_target_property(detip_render_sources detip_render SOURCES)
set(detip_made_shaders ${detip_render_sources})
list(FILTER detip_made_shaders INCLUDE REGEX "\\.meta$")
add_custom_target(detip_shaders DEPENDS ${detip_made_shaders})

# The smoke test: the platform layer's window, the frame API with tiles of installed textures, bloom, a UI pass and an
# ImGui window, screenshots. Not a CTest test, since it opens a window and reads an install (README.md here, Testing).
if(WIN32)
    add_executable(render_smoke tests/render_smoke.cpp)
    target_link_libraries(render_smoke PRIVATE detip_render detip_native_platform detip_native_miniz user32 gdi32)
    detip_render_shader(render_smoke "${CMAKE_CURRENT_SOURCE_DIR}/tests/render_smoke.hlsl" SmokeTileVS vs_6_0 ${DETIP_RENDER_SHADER_INCLUDES})
    detip_render_shader(render_smoke "${CMAKE_CURRENT_SOURCE_DIR}/tests/render_smoke.hlsl" SmokeTilePS ps_6_0 ${DETIP_RENDER_SHADER_INCLUDES})
endif()
