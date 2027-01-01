# The install step (docs/native_install.md): reads the player's game (a disc image or an extracted folder) and writes it out in the
# native formats. detip_native_install is all of it, which the launcher runs inside the game where there is no desktop;
# detip_install is a PC's command line program around it. Everything it needs is in this folder:
# the disc image reader (xdvdfs), the Xenos texture layout and untiling, shader containers and vertex decode (xenos/),
# the animation bitstream decoder (anim/), the sound project and wave bank readers (audio/), and from thirdparty
# the XMA decoder library (a DLL), miniz for the caffs' zlib streams, xxHash and nlohmann json. The converters are
# globbed from converters/ (converter.h), so a new kind is a new file there and a line in converters/converters.cpp.

file(GLOB DETIP_INSTALL_CONVERTERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/converters/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/converters/*.h")

add_library(detip_native_install STATIC
    ${DETIP_INSTALL_CONVERTERS}
    anim/bitstream.cpp
    anim/bitstream.h
    animations.cpp
    animations.h
    asset_reader.cpp
    asset_reader.h
    audio/audio_install.cpp
    audio/audio_install.h
    audio/wav_file.cpp
    audio/wav_file.h
    audio/xact_project.cpp
    audio/xact_project.h
    audio/xwb.cpp
    audio/xwb.h
    caff.cpp
    caff.h
    csv.cpp
    csv.h
    font/font_trace.cpp
    font/font_trace.h
    font/truetype.cpp
    font/truetype.h
    game_index.cpp
    game_index.h
    gltf.cpp
    gltf.h
    gltf_materials.cpp
    gltf_materials.h
    image_file.cpp
    image_file.h
    install.cpp
    install.h
    installed_files.cpp
    installed_files.h
    manifest.cpp
    manifest.h
    material_table.cpp
    material_table.h
    models.cpp
    models.h
    movie/movie_transcode.h
    output.cpp
    output.h
    progress.cpp
    progress.h
    source.cpp
    source.h
    texture_check.cpp
    texture_check.h
    texture_pngs.cpp
    texture_pngs.h
    textures.cpp
    textures.h
    work_queue.cpp
    work_queue.h
    write_file.cpp
    write_file.h
    xdvdfs.cpp
    xdvdfs.h
    xenos_texture.cpp
    xenos_texture.h
    xenos/byte_swap.h
    xenos/formats.h
    xenos/shader.cpp
    xenos/shader.h
    xenos/texture_fetch.h
    xenos/texture_untile.cpp
    xenos/texture_untile.h
    xenos/vertex_decode.cpp
    xenos/vertex_decode.h
    xenos/xg_layout.h
    xex.cpp
    xex.h
    xui/xui_classes.cpp
    xui/xui_reader.cpp
    xui/xui_reader.h
)

target_link_libraries(detip_native_install PUBLIC detip_native_options PRIVATE detip_native_dds detip_native_miniz detip_native_xxhash detip_native_json)
# The XMA decoder, LGPL, linked as the shared library it is built as (thirdparty/xma); nothing else uses it.
target_link_libraries(detip_native_install PRIVATE detip_native_xma)
# The movies (movie/movie_transcode.h) are transcoded by Media Foundation, part of Windows, and kept as they are elsewhere.
if(WIN32)
    target_sources(detip_native_install PRIVATE movie/movie_transcode_mf.cpp)
    target_link_libraries(detip_native_install PRIVATE mfplat mf mfreadwrite mfuuid shlwapi ole32 oleaut32)
else()
    target_sources(detip_native_install PRIVATE movie/movie_transcode_keep.cpp)
endif()
if(DETIP_PC_TOOLS)
    add_executable(detip_install main.cpp)
    target_link_libraries(detip_install PRIVATE detip_native_install detip_native_json)
endif()
# The byte swap uses SSSE3 shuffles on x64.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
    target_compile_options(detip_native_install PRIVATE -msse4.1)
endif()
# The model material table beside the installer, in data/: the model converter reads each shader's texture roles from it
# for the glb's glTF materials (material_table.h). The renderer copies the same file to the same place for itself.
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../data/materials/model_materials.bin" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/model_materials.bin" COPYONLY)
