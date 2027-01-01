# The native self tests, each a program of its own built from the modules it checks (the game library as a whole
# cannot be linked yet), registered with CTest. Each prints its failed checks and exits 1 when any failed.

set(DETIP_NATIVE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

# The functions of a tested module that the test never reaches call modules it does not link. Linux's linker leaves such
# functions out when each is in a section of its own.
if(LINUX)
    add_compile_options(-ffunction-sections -fdata-sections)
    add_link_options("LINKER:--gc-sections")
endif()

# Windows' linker is told to let what such functions call be missing. For the tests that need it only: a call to something
# missing that is reached ends the test.
function(detip_native_test_allow_missing name)
    if(WIN32)
        target_link_options(${name} PRIVATE "LINKER:/force:unresolved")
    endif()
endfunction()

# What a loader check compiles to read the install: the csv reader and the content layer every loader reads through,
# with the asset cache and the figures under it (assets/asset_content.h, docs/native_assets.md).
set(DETIP_NATIVE_ASSET_READING
    "${DETIP_NATIVE_ROOT}/assets/asset_cache.cpp"
    "${DETIP_NATIVE_ROOT}/assets/asset_content.cpp"
    "${DETIP_NATIVE_ROOT}/assets/asset_csv.cpp"
    "${DETIP_NATIVE_ROOT}/assets/asset_stats.cpp"
)

# A self test built from `source` and the module sources after it, run by ctest with no arguments.
function(detip_native_test name source)
    add_executable(${name} ${source} ${ARGN})
    target_link_libraries(${name} PRIVATE detip_native_core)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# The chunks a PNG file carries beside its picture, as the photos' crates (png_chunk_check.cpp).
detip_native_test(png_chunk_check png_chunk_check.cpp "${DETIP_NATIVE_ROOT}/install/png.cpp")
target_link_libraries(png_chunk_check PRIVATE detip_native_miniz)

# The guest C runtime: qsort, bsearch, tolower and the wide character classes.
file(GLOB DETIP_NATIVE_CRT_SOURCES CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/lib/crt/*.cpp")
detip_native_test(native_crt_test native_crt_test.cpp ${DETIP_NATIVE_CRT_SOURCES})

# The text calls the other systems run on in place of Windows' C runtime, held against Windows' own.
if(WIN32)
    detip_native_test(libcmt_portable_check libcmt_portable_check.cpp "${DETIP_NATIVE_ROOT}/lib/libcmt/libcmt_portable.cpp")
endif()

# Ptr, Fn, the arena and the allocator's users: ds, gl_mem, the matrix stack, the animation pose buffers.
file(GLOB DETIP_NATIVE_DS_SOURCES CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/game/ds/*.cpp")
detip_native_test(native_ptr_test native_ptr_test.cpp
    "${DETIP_NATIVE_ROOT}/game/gl/gl_mem/gl_mem_support.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_binarytree.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_bitarray.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_dynamiclist.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_handle.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_linkedlist.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_list.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_list2.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_memorycontainer.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_pagelist.cpp"
    "${DETIP_NATIVE_ROOT}/game/ds/ds_tree.cpp"
    "${DETIP_NATIVE_ROOT}/game/ml/ml_mtx/ml_mtx_stack.cpp"
    "${DETIP_NATIVE_ROOT}/game/ml/ml_mtx.cpp"
    "${DETIP_NATIVE_ROOT}/game/anim/anim_blendshape.cpp"
    "${DETIP_NATIVE_ROOT}/game/anim/anim_jointmap.cpp"
    "${DETIP_NATIVE_ROOT}/game/anim/anim_pose.cpp"
)
detip_native_test_allow_missing(native_ptr_test)

# The serialise streams, the save data codec and the serialisers built on them.
file(GLOB DETIP_NATIVE_SERIALISE_SOURCES CONFIGURE_DEPENDS
    "${DETIP_NATIVE_ROOT}/game/prim/*.cpp"
    "${DETIP_NATIVE_ROOT}/game/serialise/*.cpp"
    "${DETIP_NATIVE_ROOT}/game/serialise/serialise_stream/*.cpp"
    "${DETIP_NATIVE_ROOT}/game/serialise/serialise_file/*.cpp"
    "${DETIP_NATIVE_ROOT}/game/serialise/serialise_stream/serialise_stream_read/*.cpp"
)
detip_native_test(serialise_test serialise_test.cpp
    "${DETIP_NATIVE_ROOT}/game/gl/gl_mem/gl_mem_support.cpp"
    ${DETIP_NATIVE_DS_SOURCES}
    "${DETIP_NATIVE_ROOT}/game/ml/ml_serialise.cpp"
    "${DETIP_NATIVE_ROOT}/game/ml/ml_mtx.cpp"
    "${DETIP_NATIVE_ROOT}/game/ml/ml_rnd/ml_rnd.cpp"
    "${DETIP_NATIVE_ROOT}/game/ml/ml_vec/ml_vec_angle.cpp"
    "${DETIP_NATIVE_ROOT}/ml/ml_vec_b3.cpp"
    "${DETIP_NATIVE_ROOT}/ml/ml_rsqrt.cpp"
    "${DETIP_NATIVE_ROOT}/game/imap/imap_coord.cpp"
    "${DETIP_NATIVE_ROOT}/game/astar/astar_path.cpp"
    ${DETIP_NATIVE_SERIALISE_SOURCES}
)
target_link_libraries(serialise_test PRIVATE detip_native_platform)  # its log
detip_native_test_allow_missing(serialise_test)

# The pinata tag registry (tags_check.cpp, docs/native_tags.md 6): the base table, the numbering of mod tags whatever
# their order, keys both ways, classes and species, and the keys refused. It links the registry and the base tag tables.
detip_native_test(tags_check tags_check.cpp
    "${DETIP_NATIVE_ROOT}/game/tags/tags.cpp"
    "${DETIP_NATIVE_ROOT}/game/support/support_pinata/support_pinata_tag/support_pinata_tag_names.cpp"
)

# The platform layer's smoke test: a window, input and a tone for a few seconds. It needs a desktop, so ctest does not
# run it; run bin/platform_smoke by hand.
add_executable(platform_smoke platform_smoke.cpp)
target_link_libraries(platform_smoke PRIVATE detip_native_platform)

# The cue engine's checks on an installed sound project (docs/native_audio.md 6): every cue prepared, its longest
# duration against the wav files, and each played to its end without a device. ctest skips it when the install folder
# holds no audio. cue_render renders one cue to a wav; audio_player plays cues on the device, by hand.
set(DETIP_AUDIO_INSTALL "${DETIP_NATIVE_ROOT}/out/install/audio-dev/content" CACHE PATH "An install's content folder for the audio checks")
add_executable(cue_check cue_check.cpp)
target_link_libraries(cue_check PRIVATE detip_native_cue)
add_test(NAME cue_check COMMAND cue_check "${DETIP_AUDIO_INSTALL}" --longest 30)
set_tests_properties(cue_check PROPERTIES SKIP_RETURN_CODE 77)
add_executable(cue_render cue_render.cpp)
target_link_libraries(cue_render PRIVATE detip_native_cue)
add_executable(audio_player audio_player.cpp)
target_link_libraries(audio_player PRIVATE detip_native_cue detip_native_platform)

# The installed texts as the loctext loader gives them (the native record loc::locText_s), against what stage 1 reads
# from the game's own bundles (loctext_check.cpp): every language's assets, collision tables, lines and lookups. It
# links the loader, the csv reader, the installer's caff reader and the game's own lookups by key and by id
# (loc_string.cpp). ctest skips it when the game folder or the install holds no texts.
set(DETIP_GAME_FOLDER "${DETIP_NATIVE_ROOT}/game_files" CACHE PATH "The game folder holding Beta, for the checks against the game's own files")
set(DETIP_TEXTS_INSTALL "${DETIP_NATIVE_ROOT}/out/install/full/content" CACHE PATH "An install's content folder for the texts check")
add_executable(loctext_check loctext_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/loaders/loctext.cpp"
    "${DETIP_NATIVE_ROOT}/game/loc/loc_string.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(loctext_check PRIVATE detip_native_core detip_native_platform detip_native_miniz)
add_test(NAME loctext_check COMMAND loctext_check "${DETIP_GAME_FOLDER}" "${DETIP_TEXTS_INSTALL}")
set_tests_properties(loctext_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed misc assets as the misc loader gives them, against what stage 1 reads from the game's own pack
# (misc_check.cpp): every asset's native record (or the generic record) against the pack read as stage 1's readers
# read it, kind by kind and field by field (the kinds' checks in misc/, a file a record header as the loader's kinds
# are). It links the loader and its kinds, the index and csv readers and the installer's caff reader (through
# pack_reader.h). ctest skips it when the game folder or the install holds no misc assets.
set(DETIP_MISC_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the misc check")
file(GLOB DETIP_MISC_CHECK_KINDS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/misc/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/misc/*.h")
file(GLOB DETIP_MISC_LOADER_KINDS CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/assets/loaders/misc/*.cpp" "${DETIP_NATIVE_ROOT}/assets/loaders/misc/*.h")
add_executable(misc_check misc_check.cpp ${DETIP_MISC_CHECK_KINDS} ${DETIP_MISC_LOADER_KINDS}
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/misc.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(misc_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME misc_check COMMAND misc_check "${DETIP_GAME_FOLDER}" "${DETIP_MISC_INSTALL}")
set_tests_properties(misc_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed sound projects as the xcuelist loader gives them, against what stage 1 reads from the game's own pack
# (xcuelist_check.cpp): every wave bank, sound bank and cue record of fwaudio's, field by field. It links the loader,
# the index and csv readers and the installer's caff reader, and compiles fwaudio's record headers. ctest skips it when
# the game folder or the install holds no xcuelist assets.
set(DETIP_XCUELIST_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the xcuelist check")
add_executable(xcuelist_check xcuelist_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xcuelist.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(xcuelist_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME xcuelist_check COMMAND xcuelist_check "${DETIP_GAME_FOLDER}" "${DETIP_XCUELIST_INSTALL}")
set_tests_properties(xcuelist_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed XUI package dependency lists as the xuicachefile loader gives them, against what stage 1 reads from the
# game's own pack (xuicachefile_check.cpp): every list's native record against the chain meCacheFiles walks in the
# pack, file by file (type, aid and name). It links the loader, the index and csv readers and the installer's caff
# reader (through pack_reader.h). ctest skips it when the game folder or the install holds no xuicachefile assets.
set(DETIP_XUICACHEFILE_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the xuicachefile check")
add_executable(xuicachefile_check xuicachefile_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xuicachefile.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(xuicachefile_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME xuicachefile_check COMMAND xuicachefile_check "${DETIP_GAME_FOLDER}" "${DETIP_XUICACHEFILE_INSTALL}")
set_tests_properties(xuicachefile_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed textures as the texture loader gives them, against what stage 1 reads from the game's own pack
# (texture_check.cpp): every texture's dbTexture fields, standalone and in models, and the renderer's texture its
# d3dHeader names, through the renderer's installed texture table read from the same install; and each texture's PNG copy
# against its DDS's top level. It links the loader, the index and csv readers, the installer's caff reader, DDS reader
# and PNG copy's decode, and the renderer's library for that table (no GPU). ctest skips it when the game folder or the
# install holds no textures.
set(DETIP_TEXTURE_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the texture check")
add_executable(texture_check texture_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/texture.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
    "${DETIP_NATIVE_ROOT}/install/dds.cpp"
    "${DETIP_NATIVE_ROOT}/install/png.cpp"
    "${DETIP_NATIVE_ROOT}/install/texture_png.cpp"
)
target_link_libraries(texture_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json detip_render)
add_test(NAME texture_check COMMAND texture_check "${DETIP_GAME_FOLDER}" "${DETIP_TEXTURE_INSTALL}")
set_tests_properties(texture_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed spreadsheet tables as the xlsdata loader gives them, against what stage 1 reads from the game's own pack
# (xlsdata_check.cpp): every table's native record against the pack read as its reader reads it, row by row and field
# by field, the whole block read. It links the loader, the index and csv readers and the installer's caff reader
# (through pack_reader.h). ctest skips it when the game folder or the install holds no xlsdata assets.
set(DETIP_XLSDATA_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the xlsdata check")
add_executable(xlsdata_check xlsdata_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xlsdata.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(xlsdata_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME xlsdata_check COMMAND xlsdata_check "${DETIP_GAME_FOLDER}" "${DETIP_XLSDATA_INSTALL}")
set_tests_properties(xlsdata_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed lists of assets as the aidlist loader gives them, against what stage 1 reads from the game's own pack
# (aidlist_check.cpp): every list's native record against the pack's aids up to its zero aid, item by item (aid and
# name). It links the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest
# skips it when the game folder or the install holds no aidlist assets.
set(DETIP_AIDLIST_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the aidlist check")
add_executable(aidlist_check aidlist_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/aidlist.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(aidlist_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME aidlist_check COMMAND aidlist_check "${DETIP_GAME_FOLDER}" "${DETIP_AIDLIST_INSTALL}")
set_tests_properties(aidlist_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed stats assets as the statspinata loader gives them (the records of game/stats/stats_types.h), against what
# stage 1 reads from the game's own pack (statspinata_check.cpp): every member of every asset's record at the offset
# stage 1 reads it, and the places stage 1's readers read held against the members the native readers read there. It
# links the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it
# when the game folder or the install holds no statspinata assets.
set(DETIP_STATSPINATA_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the statspinata check")
add_executable(statspinata_check statspinata_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/statspinata.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(statspinata_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME statspinata_check COMMAND statspinata_check "${DETIP_GAME_FOLDER}" "${DETIP_STATSPINATA_INSTALL}")
set_tests_properties(statspinata_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed object parameters as the objparams loader gives them (each class's native params structs), against what
# stage 1 reads from the game's own pack (objparams_check.cpp): every member of every asset's parts at the offset stage
# 1 reads it, the bytes the game sets and the padding zero, and the places stage 1's constructs read held against the
# members the native constructs read there. It links the loader and its member tables (loaders/objparams/), the index
# and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or the
# install holds no objparams assets.
set(DETIP_OBJPARAMS_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the objparams check")
file(GLOB DETIP_OBJPARAMS_TABLES CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/assets/loaders/objparams/*.cpp" "${DETIP_NATIVE_ROOT}/assets/loaders/objparams/*.h")
add_executable(objparams_check objparams_check.cpp ${DETIP_OBJPARAMS_TABLES}
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/objparams.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(objparams_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME objparams_check COMMAND objparams_check "${DETIP_GAME_FOLDER}" "${DETIP_OBJPARAMS_INSTALL}")
set_tests_properties(objparams_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed requirement assets as the reqspinata loader gives them (the native record, an array of entries), against
# what stage 1 reads from the game's own pack (reqspinata_check.cpp): every program stepped as stage 1's evaluator
# steps it, entry by entry and operand by operand at the offsets stage 1's readers read, every other byte zero. It links
# the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when
# the game folder or the install holds no reqspinata assets.
set(DETIP_REQSPINATA_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the reqspinata check")
add_executable(reqspinata_check reqspinata_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/reqspinata.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(reqspinata_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME reqspinata_check COMMAND reqspinata_check "${DETIP_GAME_FOLDER}" "${DETIP_REQSPINATA_INSTALL}")
set_tests_properties(reqspinata_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed script assets as the script loader gives them (the native record, an array of ops), against what stage 1
# reads from the game's own pack (script_check.cpp): every script stepped as stage 1's runner steps it, op by op and
# operand by operand at the offsets stage 1's handlers read, every other byte zero. It links the loader, the index and
# csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or the
# install holds no script assets.
set(DETIP_SCRIPT_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the script check")
add_executable(script_check script_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/script.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(script_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME script_check COMMAND script_check "${DETIP_GAME_FOLDER}" "${DETIP_SCRIPT_INSTALL}")
set_tests_properties(script_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed markers assets as the marker loader gives them (the native record, an array of markers), against what
# stage 1 reads from the game's own pack (marker_check.cpp): every list stepped as markerListAlloc steps it, marker by
# marker and field by field at the offsets stage 1's readers read, every other byte zero. It links the loader, the
# index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or
# the install holds no marker assets.
set(DETIP_MARKER_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the marker check")
add_executable(marker_check marker_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/marker.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(marker_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME marker_check COMMAND marker_check "${DETIP_GAME_FOLDER}" "${DETIP_MARKER_INSTALL}")
set_tests_properties(marker_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed interrupt method tables as the interruptmethods loader gives them (the native record, the name lists
# and the definitions), against what stage 1 reads from the game's own pack (interruptmethods_check.cpp): the counts,
# the name table list by list, and every row and definition as stage 1's tableInterruptMethodsInit unpacks them. It
# links the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it
# when the game folder or the install holds no interruptmethods assets.
set(DETIP_INTERRUPTMETHODS_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the interruptmethods check")
add_executable(interruptmethods_check interruptmethods_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/interruptmethods.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(interruptmethods_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME interruptmethods_check COMMAND interruptmethods_check "${DETIP_GAME_FOLDER}" "${DETIP_INTERRUPTMETHODS_INSTALL}")
set_tests_properties(interruptmethods_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed callout assets as the callout loader gives them (the native records db::dbCallout_s), against what
# stage 1 reads from the game's own pack (callout_check.cpp): the records walked as stage 1 steps them by their types'
# sizes, each record's head and its type's fields at their offsets, the Null record last. It links the loader, the
# index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or
# the install holds no callout assets.
set(DETIP_CALLOUT_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the callout check")
add_executable(callout_check callout_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/callout.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(callout_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME callout_check COMMAND callout_check "${DETIP_GAME_FOLDER}" "${DETIP_CALLOUT_INSTALL}")
set_tests_properties(callout_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed action assets as the action loader gives them (the action module's records: abilities, lists and
# interfaces), against what stage 1 reads from the game's own pack (action_check.cpp): every word and aid, each asset's
# size its kind's. It links the loader, the index and csv readers and the installer's caff reader (through
# pack_reader.h). ctest skips it when the game folder or the install holds no action assets.
set(DETIP_ACTION_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the action check")
add_executable(action_check action_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/action.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(action_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME action_check COMMAND action_check "${DETIP_GAME_FOLDER}" "${DETIP_ACTION_INSTALL}")
set_tests_properties(action_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed models and accessory models as the model loader gives them (db::dbModel_s, its units and the scene
# graph's nodes), against what stage 1 reads from the game's own pack (model_check.cpp): every unit the converter
# installs, the scene graph's tables, its draw nodes walked together with the pack's, every index and every float
# vertex element, the cull tree, the locators, volumes, extent, joint map, switches, light volumes and vertex path; the
# model extras too; and each glb's glTF materials against the draws the game makes (model_check_materials.h). It links
# the model and texture loaders, the index and csv readers, the installer's caff reader, the renderer's library for its
# material table reader and, for --convert (a model converted from the pack in memory, before an install is made
# again), the installer's model converter. ctest skips it when the game folder or the install holds no models.
set(DETIP_MODEL_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the model check")
add_executable(model_check model_check.cpp model_check_materials.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/model.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/texture.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
    "${DETIP_NATIVE_ROOT}/install/dds.cpp"
    "${DETIP_NATIVE_ROOT}/install/gltf.cpp"
    "${DETIP_NATIVE_ROOT}/install/gltf_materials.cpp"
    "${DETIP_NATIVE_ROOT}/install/material_table.cpp"
    "${DETIP_NATIVE_ROOT}/install/models.cpp"
    "${DETIP_NATIVE_ROOT}/install/png.cpp"
    "${DETIP_NATIVE_ROOT}/install/texture_png.cpp"
    "${DETIP_NATIVE_ROOT}/install/texture_pngs.cpp"
    "${DETIP_NATIVE_ROOT}/install/textures.cpp"
    "${DETIP_NATIVE_ROOT}/install/xenos_texture.cpp"
    "${DETIP_NATIVE_ROOT}/install/xenos/shader.cpp"
    "${DETIP_NATIVE_ROOT}/install/xenos/texture_untile.cpp"
    "${DETIP_NATIVE_ROOT}/install/xenos/vertex_decode.cpp"
)
# The glTF materials are checked with the renderer's reader of the material table (render/models/model_materials.h).
target_link_libraries(model_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json detip_native_xxhash detip_render)
target_compile_definitions(model_check PRIVATE DETIP_MODEL_MATERIALS="${DETIP_NATIVE_ROOT}/data/materials/model_materials.bin")
# The converter's texture untiling uses SSSE3 shuffles on x64, as the installer does.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
    target_compile_options(model_check PRIVATE -msse4.1)
endif()
add_test(NAME model_check COMMAND model_check "${DETIP_GAME_FOLDER}" "${DETIP_MODEL_INSTALL}")
set_tests_properties(model_check PROPERTIES SKIP_RETURN_CODE 77)
# The vertex paths alone (model_check --vertex-paths): the models and the model extras (modelextras, the garden
# backgrounds' vertex paths) that have unit 21, every node, link, path and point list against the pack.
add_test(NAME vertexpath_check COMMAND model_check "${DETIP_GAME_FOLDER}" "${DETIP_MODEL_INSTALL}" --vertex-paths)
set_tests_properties(vertexpath_check PROPERTIES SKIP_RETURN_CODE 77)

# The title theme played the way the game plays it (title_theme_check.cpp, docs/native_progress_title_audio.md):
# fwaudio started as audioMainInit starts it, both sound projects loaded through the xcuelist loader into audioLoad,
# then MUSstartscreen_startscreen prepared, played and ticked through fwaudio's C interface as the scene's stream stack
# does, on the cue engine and the mixer. It links fwaudio whole with the libraries it calls (linkedlist, maths) and the
# loader with the index and csv readers. ctest runs it without a device; run bin/title_theme_check by hand to hear it.
# ctest skips it when the install holds no audio.
set(DETIP_TITLE_THEME_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the title theme check")
file(GLOB DETIP_NATIVE_FWAUDIO_SOURCES CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/lib/fwaudio/*.cpp")
add_executable(title_theme_check title_theme_check.cpp ${DETIP_NATIVE_FWAUDIO_SOURCES} ${DETIP_NATIVE_CRT_SOURCES}
    "${DETIP_NATIVE_ROOT}/game/audio/audio_main_std.cpp"
    "${DETIP_NATIVE_ROOT}/lib/hash/elfhash.cpp"
    "${DETIP_NATIVE_ROOT}/lib/linkedlist/linkedlist.cpp"
    "${DETIP_NATIVE_ROOT}/lib/maths/rand.cpp"
    "${DETIP_NATIVE_ROOT}/lib/maths/randf.cpp"
    "${DETIP_NATIVE_ROOT}/math/math_scalar.cpp"
    "${DETIP_NATIVE_ROOT}/math/math_scalar_b4.cpp"
    "${DETIP_NATIVE_ROOT}/math/math_trig.cpp"
    "${DETIP_NATIVE_ROOT}/math/math_vec.cpp"
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xcuelist.cpp"
)
target_compile_definitions(title_theme_check PRIVATE DETIP_TITLE_THEME_INSTALL="${DETIP_TITLE_THEME_INSTALL}")
target_link_libraries(title_theme_check PRIVATE detip_native_core detip_native_platform detip_native_cue detip_native_json)
if(WIN32)
    target_link_options(title_theme_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME title_theme_check COMMAND title_theme_check "${DETIP_TITLE_THEME_INSTALL}" --offline --seconds 4)
set_tests_properties(title_theme_check PROPERTIES SKIP_RETURN_CODE 77)

# The title theme from the ambient tune controller (title_tune_check.cpp, docs/native_progress_title_audio.md): the game
# library linked whole with the link stubs, as the native program links it, then the boot's pieces the sound needs,
# audioMainInit, the controller made from its parameters asset in a garden slot scene and ticked with the scene's
# streams, audioMainTick and the mixer. It fails when a link stub runs on the way. ctest runs it without a device; run
# bin/title_tune_check by hand to hear it. ctest skips it when the install holds no audio.
file(GLOB DETIP_TITLE_TUNE_STUB_SOURCES CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/app/stubs/*.cpp")
add_executable(title_tune_check title_tune_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_compile_definitions(title_tune_check PRIVATE DETIP_TITLE_TUNE_INSTALL="${DETIP_TITLE_THEME_INSTALL}")
target_link_libraries(title_tune_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
if(WIN32)
    target_link_options(title_tune_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME title_tune_check COMMAND title_tune_check "${DETIP_TITLE_THEME_INSTALL}" --offline --seconds 4)
set_tests_properties(title_tune_check PROPERTIES SKIP_RETURN_CODE 77)

# Made up mod tags through the game's own code (mod_tags_check.cpp, docs/native_fabric_pinatas.md): the names, anim table
# slots, auto stats, saves, wild cards, tables and tag groups that once knew the game's tags only. It links the game
# library whole with the link stubs, as title_tune_check does. ctest skips it without an install.
add_executable(mod_tags_check mod_tags_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_compile_definitions(mod_tags_check PRIVATE DETIP_MOD_TAGS_INSTALL="${DETIP_TEXTS_INSTALL}")
target_link_libraries(mod_tags_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
if(WIN32)
    target_link_options(mod_tags_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME mod_tags_check COMMAND mod_tags_check "${DETIP_TEXTS_INSTALL}")
set_tests_properties(mod_tags_check PROPERTIES SKIP_RETURN_CODE 77)

# The mod tags inside the bytes a save keeps whole (mod_saves_check.cpp, docs/native_tags.md 3.9): the profile's history,
# alerts and lists, a crate's stored params, and a crate that waits with what is packed in it, each saved under other
# numbers and without its mod. It links the game library whole, as mod_tags_check does.
add_executable(mod_saves_check mod_saves_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(mod_saves_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
if(WIN32)
    target_link_options(mod_saves_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME mod_saves_check COMMAND mod_saves_check)

# What a garden's lists hold of the objects whose mod is missing (dormant_lists_check.cpp, docs/native_tags.md 3.6), tried
# on the gardens it is given. It links the game library whole, as mod_tags_check does.
add_executable(dormant_lists_check dormant_lists_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(dormant_lists_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
if(WIN32)
    target_link_options(dormant_lists_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME dormant_lists_check COMMAND dormant_lists_check)
set_tests_properties(dormant_lists_check PROPERTIES SKIP_RETURN_CODE 77)

# The player's saves moved to another folder (save_move_check.cpp), as on Android once the shared storage may be used.
add_executable(save_move_check save_move_check.cpp)
target_link_libraries(save_move_check PRIVATE detip_native_platform)
add_test(NAME save_move_check COMMAND save_move_check)

# The machines with settings of their own (device_settings_check.cpp, docs/native_settings.md): every size fits the screen and
# every preset's value is one the settings take. It links the game library whole, as mod_tags_check does.
add_executable(device_settings_check device_settings_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(device_settings_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
if(WIN32)
    target_link_options(device_settings_check PRIVATE "LINKER:/errorlimit:0")
endif()
foreach(machine macbook-neo steam-deck)
    add_test(NAME "device_settings_check ${machine}" COMMAND device_settings_check ${machine})
endforeach()

# The assets made for mods in the game's own asset system (made_assets_check.cpp, docs/native_fabric.md): found by name, by
# aid and in a list after the installed ones, opened, and a language's texts with the made ones in them. It links the game
# library whole, as mod_tags_check does. ctest skips it without an install.
add_executable(made_assets_check made_assets_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(made_assets_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue)
if(WIN32)
    target_link_options(made_assets_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME made_assets_check COMMAND made_assets_check "${DETIP_TEXTS_INSTALL}")
set_tests_properties(made_assets_check PROPERTIES SKIP_RETURN_CODE 77)

# The species as mods name them (mod_species_check.cpp, docs/native_fabric.md): a row for each in TiP/Pinatas and every way
# to name one. It links the game library whole, as mod_tags_check does.
add_executable(mod_species_check mod_species_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(mod_species_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue detip_native_fabric)
if(WIN32)
    target_link_options(mod_species_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME mod_species_check COMMAND mod_species_check)

# The pinata asset of mods (pinatas_check.cpp, docs/native_fabric_pinatas.md): files broken in one way each refused with their
# reasons, then a species made from one of the game's, its record, requirements, texts and model read by the game's loaders.
# It links the game library whole, as mod_tags_check does. ctest skips it without an install.
add_executable(pinatas_check pinatas_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(pinatas_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue detip_native_fabric detip_native_json detip_native_stb_image)
if(WIN32)
    target_link_options(pinatas_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME pinatas_check COMMAND pinatas_check "${DETIP_TEXTS_INSTALL}")
set_tests_properties(pinatas_check PROPERTIES SKIP_RETURN_CODE 77)

# The item asset of mods (items_check.cpp, docs/native_fabric_items.md): files broken in one way each refused with their reasons,
# then a fruit and a toy without a base, items from one of the game's and an old mod's item class: their records, texts, tag
# groups, costs and shop rows. It links the game library whole, as mod_tags_check does. ctest skips it without an install.
add_executable(items_check items_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(items_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue detip_native_fabric detip_native_json detip_native_stb_image)
if(WIN32)
    target_link_options(items_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME items_check COMMAND items_check "${DETIP_TEXTS_INSTALL}")
set_tests_properties(items_check PROPERTIES SKIP_RETURN_CODE 77)

# The strategy asset of mods (strategies_check.cpp, docs/native_fabric_strategies.md): files broken in one way each refused with
# their reasons, doubtful ones warned about, and a good one compared with the program made from it. It links the game library
# whole, as mod_tags_check does. ctest skips it without an install.
add_executable(strategies_check strategies_check.cpp ${DETIP_TITLE_TUNE_STUB_SOURCES})
target_link_libraries(strategies_check PRIVATE detip_native_game detip_native_ui detip_native_assets detip_native_platform detip_render detip_native_cue detip_native_fabric detip_native_json)
if(WIN32)
    target_link_options(strategies_check PRIVATE "LINKER:/errorlimit:0")
endif()
add_test(NAME strategies_check COMMAND strategies_check "${DETIP_TEXTS_INSTALL}")
set_tests_properties(strategies_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed XUI packages as the xuipackage loader gives them (ui::uiXuiPackageData_s, every .xur's object tree),
# against what stage 1 reads from the game's own pack (xuipackage_check.cpp): every package's archive read and each
# file decoded with the install's XUIB reader, file by file, node by node, property by property and keyframe by
# keyframe. It links the loader, the index and csv readers, the installer's caff reader (through pack_reader.h) and its
# XUI reader. ctest skips it when the game folder or the install holds no xuipackage assets.
set(DETIP_XUIPACKAGE_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the xuipackage check")
add_executable(xuipackage_check xuipackage_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xuipackage.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
    "${DETIP_NATIVE_ROOT}/install/xui/xui_classes.cpp"
    "${DETIP_NATIVE_ROOT}/install/xui/xui_reader.cpp"
)
target_link_libraries(xuipackage_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME xuipackage_check COMMAND xuipackage_check "${DETIP_GAME_FOLDER}" "${DETIP_XUIPACKAGE_INSTALL}")
set_tests_properties(xuipackage_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed XUI load lists as the xuiloadlist loader gives them (ui::uiXuiLoadList_s), against the game's own pack
# (xuiloadlist_check.cpp): every list's chain of entries as the beta PDB lays it out, entry by entry (type and name).
# No stage 1 code reads a load list. It links the loader, the index and csv readers and the installer's caff reader
# (through pack_reader.h). ctest skips it when the game folder or the install holds no xuiloadlist assets.
set(DETIP_XUILOADLIST_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the xuiloadlist check")
add_executable(xuiloadlist_check xuiloadlist_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xuiloadlist.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(xuiloadlist_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME xuiloadlist_check COMMAND xuiloadlist_check "${DETIP_GAME_FOLDER}" "${DETIP_XUILOADLIST_INSTALL}")
set_tests_properties(xuiloadlist_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed UI menu items assets as the uimenuitems loader gives them (db::dbUIMenuItems_s), against what stage 1
# reads from the game's own pack (uimenuitems_check.cpp): every asset's op codes stepped as the shops' list and the
# avatar info screen step them, item by item, each member against the value at the offset stage 1 reads it. It links
# the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when
# the game folder or the install holds no uimenuitems assets.
set(DETIP_UIMENUITEMS_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the uimenuitems check")
add_executable(uimenuitems_check uimenuitems_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/uimenuitems.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(uimenuitems_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME uimenuitems_check COMMAND uimenuitems_check "${DETIP_GAME_FOLDER}" "${DETIP_UIMENUITEMS_INSTALL}")
set_tests_properties(uimenuitems_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed bitmap fonts as the font loader gives them (db::dbFont_s), against the game's own caffs in Beta/font/
# (font_check.cpp): the header, every character's glyph from the bit packed table, every glyph's texture coordinates,
# the texture's name and its installed DDS. No stage 1 code reads a font. ctest skips it when the game folder or the
# install holds no font assets.
set(DETIP_FONT_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the font check")
add_executable(font_check font_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/font.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
    "${DETIP_NATIVE_ROOT}/install/dds.cpp"
)
target_link_libraries(font_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME font_check COMMAND font_check "${DETIP_GAME_FOLDER}" "${DETIP_FONT_INSTALL}")
set_tests_properties(font_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed font cache files as the fontcacheabc and fontcachesbm loaders give them, against the game's own files
# the meta font lists name (fontcache_check.cpp): every ABCInfo record field by field, every glyph stream's offset and
# its pixels against the installed DDS pages, and every glyph an ABC file names found in its strike bitmap. ctest skips
# it when the game folder or the install holds no font cache assets.
set(DETIP_FONTCACHE_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the font cache check")
add_executable(fontcache_check fontcache_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/fontcacheabc.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/fontcachesbm.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
    "${DETIP_NATIVE_ROOT}/install/dds.cpp"
)
target_link_libraries(fontcache_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME fontcache_check COMMAND fontcache_check "${DETIP_GAME_FOLDER}" "${DETIP_FONTCACHE_INSTALL}")
set_tests_properties(fontcache_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed skeleton assets as the skeleton loader gives them (skeleton::dbSkeleton_s), against what stage 1 reads
# from the game's own pack (skeleton_check.cpp): every asset's entries stepped as skeletonInstConstruct steps them,
# each entry's type and its extra's members by the beta PDB's layout, and every jointRef within a model's joint map. It
# links the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it
# when the game folder or the install holds no skeleton assets.
set(DETIP_SKELETON_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the skeleton check")
add_executable(skeleton_check skeleton_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/skeleton.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(skeleton_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME skeleton_check COMMAND skeleton_check "${DETIP_GAME_FOLDER}" "${DETIP_SKELETON_INSTALL}")
set_tests_properties(skeleton_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed anim table assets as the animtable loader gives them (anim::animTableAsset_s), against what stage 1
# reads from the game's own pack (animtable_check.cpp): the counts, and every entry and alias member by member where
# animTableInitAsset points the lists and meBuildTable reads them. It links the loader, the index and csv readers and
# the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or the install holds no
# animtable assets.
set(DETIP_ANIMTABLE_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the animtable check")
add_executable(animtable_check animtable_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/animtable.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(animtable_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME animtable_check COMMAND animtable_check "${DETIP_GAME_FOLDER}" "${DETIP_ANIMTABLE_INSTALL}")
set_tests_properties(animtable_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed anim events assets as the animevents loader gives them (anim::animEvent_s records in one block),
# against what stage 1 reads from the game's own pack (animevents_check.cpp): every asset's events stepped as stage 1
# steps them (by the event type table's sizes) beside the records stepped as the native readers step them, event by
# event: the type, the common part and every member of the type's structure at the offset stage 1 reads it. It links
# the loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when
# the game folder or the install holds no animevents assets.
set(DETIP_ANIMEVENTS_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the animevents check")
add_executable(animevents_check animevents_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/animevents.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(animevents_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME animevents_check COMMAND animevents_check "${DETIP_GAME_FOLDER}" "${DETIP_ANIMEVENTS_INSTALL}")
set_tests_properties(animevents_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed turning circle assets as the turningcircle loader gives them (turningcircle::turningCircleInst_s),
# against what stage 1 reads from the game's own pack (turningcircle_check.cpp): every gait's speed range and five radii
# where turningCircleGetRadiusData and turningCircleGetRadiusForAnim read them. It links the loader, the index and csv
# readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or the install
# holds no turningcircle assets.
set(DETIP_TURNINGCIRCLE_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the turningcircle check")
add_executable(turningcircle_check turningcircle_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/turningcircle.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(turningcircle_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME turningcircle_check COMMAND turningcircle_check "${DETIP_GAME_FOLDER}" "${DETIP_TURNINGCIRCLE_INSTALL}")
set_tests_properties(turningcircle_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed expression assets as the expression loader gives them (pinatajuice::pinatajuiceExpressionParams_s and
# avatar::avatarExpressionDatabaseAsset_s), against what stage 1 reads from the game's own pack (expression_check.cpp):
# the params' gabble time and nine expressions where pinatajuiceExpressionSetupParams reads them, and each database's
# pairs as avatarExpressionConstruct counts and reads them. It links the loader, the index and csv readers and the
# installer's caff reader (through pack_reader.h). ctest skips it when the game folder or the install holds no
# expression assets.
set(DETIP_EXPRESSION_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the expression check")
add_executable(expression_check expression_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/expression.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(expression_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME expression_check COMMAND expression_check "${DETIP_GAME_FOLDER}" "${DETIP_EXPRESSION_INSTALL}")
set_tests_properties(expression_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed fx emitter and fx particle assets as the fxemitter and fxparticle loaders give them (one block of
# fx::fxNextGenOpCode_s records each), against what stage 1 reads from the game's own pack (fxopcode_check.cpp): every
# stream walked as stage 1 walks it (by the opcode table's sizes) beside the records stepped as the native readers step
# them, record by record: the opcode and every member of its structure at the offset stage 1 reads it, every other byte
# of the pack's record zero. One program, a test for each type. It links both loaders, the index and csv readers and the
# installer's caff reader (through pack_reader.h). ctest skips a test when the game folder or the install holds no
# assets of its type.
set(DETIP_FX_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the fx checks")
add_executable(fxopcode_check fxopcode_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/fxemitter.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/fxparticle.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(fxopcode_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME fxemitter_check COMMAND fxopcode_check "${DETIP_GAME_FOLDER}" "${DETIP_FX_INSTALL}" fxemitter)
add_test(NAME fxparticle_check COMMAND fxopcode_check "${DETIP_GAME_FOLDER}" "${DETIP_FX_INSTALL}" fxparticle)
set_tests_properties(fxemitter_check fxparticle_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed fx rumble assets as the fxrumble loader gives them (pad::dbPadRumble_s), against what stage 1 reads from
# the game's own pack (fxrumble_check.cpp): the time, local flag and both motors' keys, oscillation and band where
# padHardwareRumbleExecAsset, meRumbleTick and meCalcDistanceLevel read them. ctest skips it when the game folder or the
# install holds no fxrumble assets.
add_executable(fxrumble_check fxrumble_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/fxrumble.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(fxrumble_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME fxrumble_check COMMAND fxrumble_check "${DETIP_GAME_FOLDER}" "${DETIP_FX_INSTALL}")
set_tests_properties(fxrumble_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed fx camera shake assets as the fxcamshake loader gives them (cam::camShakeDb_s), against what stage 1
# reads from the game's own pack (fxcamshake_check.cpp): the five values where camShakeExecAsset reads them. ctest skips
# it when the game folder or the install holds no fxcamshake assets.
add_executable(fxcamshake_check fxcamshake_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/fxcamshake.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(fxcamshake_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME fxcamshake_check COMMAND fxcamshake_check "${DETIP_GAME_FOLDER}" "${DETIP_FX_INSTALL}")
set_tests_properties(fxcamshake_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed garden feature assets as the gardenfeature loader gives them (garden::gardenFeatureAsset_s), against
# what stage 1 reads from the game's own pack (gardenfeature_check.cpp): every asset stepped as gardenFeatureInstAlloc
# steps it, each feature's type and members where the garden feature scene controller reads them (a surface's tag, step
# and every point of its area, a tag's tag and placement, a tag group's name, placement and flag). It links the loader,
# the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game
# folder or the install holds no gardenfeature assets.
set(DETIP_GARDEN_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the garden data checks")
add_executable(gardenfeature_check gardenfeature_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/gardenfeature.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(gardenfeature_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME gardenfeature_check COMMAND gardenfeature_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(gardenfeature_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed bif specs as the bifspecpinata loader gives them (bif::dbBifSpecItem_s), against what stage 1 reads from
# the game's own pack (bifspecpinata_check.cpp): every spec's items stepped as the spec parser steps them, each item's
# kind and members where its handler reads them, its own template where the data holds it. It links the loader, the
# index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or
# the install holds no bifspecpinata assets.
add_executable(bifspecpinata_check bifspecpinata_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/bifspecpinata.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(bifspecpinata_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME bifspecpinata_check COMMAND bifspecpinata_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(bifspecpinata_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed animations as the anim loader gives them (anim::animBase and what it points at), against what stage 1
# reads from the game's own pack (anim_check.cpp): the header, every joint of the pose, the symbol tables, the LOD
# table, the scale inheritance bits, the root motion, and every frame of both streams as the bitstream codec decodes
# them (the installer's port of stage 1's decoder), with the joints and weights each stream animates. It links the
# loader, the index and csv readers, the installer's caff reader and its bitstream decoder. ctest skips it when the game
# folder or the install holds no anim assets.
set(DETIP_ANIM_INSTALL "${DETIP_TEXTS_INSTALL}" CACHE PATH "An install's content folder for the animation check")
add_executable(anim_check anim_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/anim.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/json_flat.cpp"
    "${DETIP_NATIVE_ROOT}/install/anim/bitstream.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(anim_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME anim_check COMMAND anim_check "${DETIP_GAME_FOLDER}" "${DETIP_ANIM_INSTALL}")
set_tests_properties(anim_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed state tables as the statetable loader gives them (actor::actorBodyStateTableEntry_s, ended by an entry of
# no stateId), against what stage 1 reads from the game's own pack (statetable_check.cpp): the entry count and every
# entry's four texts. It links the loader, the index and csv readers and the installer's caff reader (through
# pack_reader.h). ctest skips it when the game folder or the install holds no statetable assets.
add_executable(statetable_check statetable_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/statetable.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(statetable_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME statetable_check COMMAND statetable_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(statetable_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed script tables as the scripttable loader gives them (actor::actorMindScriptTableEntry_s, ended by an entry of
# no name), against what stage 1 reads from the game's own pack (scripttable_check.cpp): the entry count and every
# entry's two texts. It links the loader, the index and csv readers and the installer's caff reader (through
# pack_reader.h). ctest skips it when the game folder or the install holds no scripttable assets.
add_executable(scripttable_check scripttable_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/scripttable.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(scripttable_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME scripttable_check COMMAND scripttable_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(scripttable_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed tag groups as the taggroup loader gives them (support::supportPinataTagGroupAsset_s), against what stage 1
# reads from the game's own pack (taggroup_check.cpp): every asset stepped as meReadAsset steps it, item by item, the
# typeId and every member where stage 1 reads it. It links the loader, the index and csv readers and the installer's
# caff reader (through pack_reader.h). ctest skips it when the game folder or the install holds no taggroup assets.
add_executable(taggroup_check taggroup_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/taggroup.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(taggroup_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME taggroup_check COMMAND taggroup_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(taggroup_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed pips as the pip loader gives them (ui::uiPipAsset_s, ended by an end item), against what stage 1 reads
# from the game's own pack (pip_check.cpp): every asset stepped as the pip scene steps its items, item by item, the type
# and every member where stage 1 reads it. It links the loader, the index and csv readers and the installer's caff
# reader (through pack_reader.h). ctest skips it when the game folder or the install holds no pip assets.
add_executable(pip_check pip_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/pip.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(pip_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME pip_check COMMAND pip_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(pip_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed entry point assets as the entry point loader gives them (garden::gardenEntryPointAsset_s, the records
# grouped by type), against what stage 1 reads from the game's own pack (entrypoint_check.cpp): every asset stepped as
# dbIdGetNextOfType steps its records, each compared with the next of its type, member by member. It links the loader,
# the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder
# or the install holds no entry point assets.
add_executable(entrypoint_check entrypoint_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/entrypoint.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(entrypoint_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME entrypoint_check COMMAND entrypoint_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(entrypoint_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed pinata script assets, as the pinata script loader gives them to the game (pinatascriptAsset_s), against
# what stage 1 reads from the game's own pack (scriptpinata_check.cpp): every script stepped as the script system steps
# its commands, each command's opcode and record compared byte for byte where its handler reads them. It links the
# loader, the index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the
# game folder or the install holds no pinata script assets.
add_executable(scriptpinata_check scriptpinata_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/scriptpinata.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(scriptpinata_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME scriptpinata_check COMMAND scriptpinata_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(scriptpinata_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed mind script assets, as the actor goals loader gives them to the game (actorMindScriptAsset_s), against
# what stage 1 reads from the game's own pack (actorgoals_check.cpp): every script stepped as actorMindScriptBegin steps
# its goals, each goal's type and settings compared member by member where the guest and the native extra structures
# keep them. It links the loader, the index and csv readers and the installer's caff reader (through pack_reader.h).
# ctest skips it when the game folder or the install holds no mind script assets.
add_executable(actorgoals_check actorgoals_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/actorgoals.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(actorgoals_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME actorgoals_check COMMAND actorgoals_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(actorgoals_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed movies against the game's own (movie_check.cpp): both decoded by the platform's movie decoder, picture
# for picture (size, count, times, luma PSNR) and their sound (channels, rate, length). It links the index reader and the
# platform layer. ctest skips it when the game folder or the install holds no movies.
add_executable(movie_check movie_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
)
target_link_libraries(movie_check PRIVATE detip_native_core detip_native_platform detip_native_json)
add_test(NAME movie_check COMMAND movie_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(movie_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed cutscenes as the cutscene loader gives them (db::dbCutscene_s, each object's animation an
# anim::animBase), against what stage 1 reads from the game's own pack (cutscene_check.cpp): the head, every camera's
# streams key by key, every object's name, scale, tag and flags, and each object's animation as anim_check compares an
# animation (anim_compare.h). It links the cutscene and anim loaders, the index and csv readers, the installer's caff
# reader and its bitstream decoder. ctest skips it when the game folder or the install holds no cutscene assets.
add_executable(cutscene_check cutscene_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/anim.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/json_flat.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/cutscene.cpp"
    "${DETIP_NATIVE_ROOT}/install/anim/bitstream.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(cutscene_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME cutscene_check COMMAND cutscene_check "${DETIP_GAME_FOLDER}" "${DETIP_ANIM_INSTALL}")
set_tests_properties(cutscene_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed cutscene event lists as the cutsceneevents loader gives them (cutscene::cutsceneEvent_s records in one
# block, the end event last), against what stage 1 reads from the game's own pack (cutsceneevents_check.cpp): every
# list stepped as stage 1 steps it (by the event size table) beside the records stepped as the native player steps
# them, event by event: the id, the times and every member where stage 1's handlers read it. It links the loader, the
# index and csv readers and the installer's caff reader (through pack_reader.h). ctest skips it when the game folder or
# the install holds no cutsceneevents assets.
add_executable(cutsceneevents_check cutsceneevents_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/cutsceneevents.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(cutsceneevents_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME cutsceneevents_check COMMAND cutsceneevents_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(cutsceneevents_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed vincedata assets as the vincedata loader gives them (the meta font lists, the pre cache lists and the
# completed records theme), against the game's own files in Beta/vincedata (vincedata_check.cpp): every meta font
# read as MetaFontCollection::Init reads its lines, every pre cache character, and the theme package's metadata and
# every image byte for byte. It links the loader and the index and csv readers. ctest skips it when the game folder or
# the install holds no vincedata assets.
add_executable(vincedata_check vincedata_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/vincedata.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(vincedata_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME vincedata_check COMMAND vincedata_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(vincedata_check PROPERTIES SKIP_RETURN_CODE 77)

# The installed save thumbnails as the xenontv loader gives them (support::supportPinataSaveGameThumbnail_s), against
# the game's own PNG files at the root of the game folder (xenontv_check.cpp): every thumbnail byte for byte, its size
# against the file's IHDR. It links the loader and the index and csv readers. ctest skips it when the game folder or the
# install holds no save thumbnails.
add_executable(xenontv_check xenontv_check.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/xenontv.cpp"
    "${DETIP_NATIVE_ROOT}/install/asset_reader.cpp"
    "${DETIP_NATIVE_ROOT}/install/caff.cpp"
)
target_link_libraries(xenontv_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)
add_test(NAME xenontv_check COMMAND xenontv_check "${DETIP_GAME_FOLDER}" "${DETIP_GARDEN_INSTALL}")
set_tests_properties(xenontv_check PROPERTIES SKIP_RETURN_CODE 77)

# The asset cache (asset_cache_check.cpp, docs/native_assets.md 8): its policy, both levels kept and trimmed least
# recently used first, the content layer reading through it, small files read ahead and the shelf.
add_executable(asset_cache_check asset_cache_check.cpp ${DETIP_NATIVE_ASSET_READING} "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp" "${DETIP_NATIVE_ROOT}/assets/asset_read_ahead.cpp" "${DETIP_NATIVE_ROOT}/assets/asset_shelf.cpp")
target_link_libraries(asset_cache_check PRIVATE detip_native_core detip_native_platform detip_native_json detip_native_xxhash)
add_test(NAME asset_cache_check COMMAND asset_cache_check)

# The renderer's shader files read ahead (shader_files_check.cpp, docs/native_rhi.md 14.6): the same shaders with the
# thread and without it, and never an older file than the one on the disk.
add_executable(shader_files_check shader_files_check.cpp)
target_link_libraries(shader_files_check PRIVATE detip_render)
add_test(NAME shader_files_check COMMAND shader_files_check)

# The model roles' texture slots, which the shaders name themselves (model_slots_check.cpp): apart in every material of the
# table.
add_executable(model_slots_check model_slots_check.cpp)
target_link_libraries(model_slots_check PRIVATE detip_render)
add_test(NAME model_slots_check COMMAND model_slots_check "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data/model_materials.bin")

# The lowest alpha read from a texture's data as it is uploaded (texture_alpha_check.cpp).
add_executable(texture_alpha_check texture_alpha_check.cpp)
target_link_libraries(texture_alpha_check PRIVATE detip_render)
add_test(NAME texture_alpha_check COMMAND texture_alpha_check)

# The game controllers through the platform's pump (pad_check.cpp, docs/detip_native.md), with SDL's virtual gamepads:
# a pad added and removed in play, its buttons and stick, and frames run inside another pump.
add_executable(pad_check pad_check.cpp)
target_link_libraries(pad_check PRIVATE detip_native_core detip_native_platform detip_native_sdl3)
add_test(NAME pad_check COMMAND pad_check)
set_tests_properties(pad_check PROPERTIES SKIP_RETURN_CODE 77)

# The saves that are written whole or not at all (save_file_check.cpp, docs/detip_native.md): every way a save can fail,
# and a program that ends at each step of the exchange.
add_executable(save_file_check save_file_check.cpp)
target_link_libraries(save_file_check PRIVATE detip_native_core detip_native_platform)
add_test(NAME save_file_check COMMAND save_file_check)

# The asset workers (asset_workers_check.cpp, docs/native_assets.md 3.8): the classes served in order, a queued aid
# moved up or taken back, and a stop dropping what is still queued.
add_executable(asset_workers_check asset_workers_check.cpp "${DETIP_NATIVE_ROOT}/assets/asset_workers.cpp")
target_link_libraries(asset_workers_check PRIVATE detip_native_core detip_native_platform)
add_test(NAME asset_workers_check COMMAND asset_workers_check)

# How long the animation, reqspinata and interruptmethods loaders take per asset (loader_bench.cpp,
# docs/native_profiling.md 10): it measures and checks nothing, so ctest does not run it.
add_executable(loader_bench loader_bench.cpp
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/anim.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/json_flat.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/reqspinata.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/interruptmethods.cpp"
)
target_link_libraries(loader_bench PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json)

# The asset kinds of a mod's custom variant and their pictures (variants_check.cpp, docs/native_fabric_variants.md): read
# through the fabric as the game reads them, the broken files refused with their reasons, the part pictures' levels. With
# DETIP_VARIANT_MODS naming a folder that holds the old build's variant mods, theirs are checked too.
set(DETIP_VARIANT_MODS "" CACHE PATH "A folder holding the old build's variant mods for the variants check")
add_executable(variants_check variants_check.cpp variants_stand_in.cpp
    "${DETIP_NATIVE_ROOT}/game/modding/materials/material_asset.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/modding_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_assets.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_palettes.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_read.cpp"
)
target_link_libraries(variants_check PRIVATE detip_native_core detip_native_platform detip_native_fabric detip_native_json detip_native_stb_image detip_render)
add_test(NAME variants_check COMMAND variants_check ${DETIP_VARIANT_MODS})

# An author's own model read and built as the game's (authored_check.cpp, docs/native_fabric_models.md): a small one made in the
# check, posed the author's way and the game's, and the broken and hostile files refused. With an install's content folder its
# files are read back by the game's loaders too.
file(GLOB DETIP_NATIVE_AUTHORED CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/assets/authored/*.cpp")
add_executable(authored_check authored_check.cpp ${DETIP_NATIVE_AUTHORED}
    ${DETIP_NATIVE_ASSET_READING}
    "${DETIP_NATIVE_ROOT}/assets/asset_index.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/anim.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/json_flat.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/model.cpp"
    "${DETIP_NATIVE_ROOT}/assets/loaders/texture.cpp"
)
target_link_libraries(authored_check PRIVATE detip_native_core detip_native_platform detip_native_miniz detip_native_json detip_native_xxhash detip_render)
add_test(NAME authored_check COMMAND authored_check --content "${DETIP_MODEL_INSTALL}")

# The library that loads mods (fabric_check.cpp, docs/native_fabric.md): small mods made here for each kind of asset and
# each way to be broken, then every real old mod in the repository, which must load as it is. The second exits 77, skipped,
# when there are none.
file(GLOB DETIP_NATIVE_MODDING_NAMES CONFIGURE_DEPENDS "${DETIP_NATIVE_ROOT}/game/modding/names/*.cpp")
list(APPEND DETIP_NATIVE_MODDING_NAMES avatars_stand_in.cpp)
add_executable(fabric_check fabric_check.cpp ${DETIP_NATIVE_MODDING_NAMES}
    "${DETIP_NATIVE_ROOT}/platform/platform_log.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/packets.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/modding_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_assets.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_notes.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_read.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/worlds/level_kinds.cpp"
)
target_link_libraries(fabric_check PRIVATE detip_native_core detip_native_fabric detip_native_json detip_native_stb_image detip_render)
add_test(NAME fabric_check COMMAND fabric_check)
set(DETIP_OLD_PROJECT "${DETIP_NATIVE_ROOT}/../Detip_old" CACHE PATH "The old DeTiP project, whose mods the old mods checks read; they are skipped without it")
add_test(NAME fabric_old_mods_check COMMAND fabric_check --old-mods "${DETIP_OLD_PROJECT}")
set_tests_properties(fabric_old_mods_check PROPERTIES SKIP_RETURN_CODE 77 DEPENDS fabric_check)

# The mods' windows (fabric_ui_check.cpp, docs/native_fabric_ui.md), drawn without a screen: every kind of asset opened in
# its editor and saved as it was, edited, undone and dragged with a mouse and a keyboard of the test's own. Then the same
# round trip over copies of the real old mods; it exits 77, skipped, when there are none.
add_executable(fabric_ui_check fabric_ui_check.cpp ${DETIP_NATIVE_MODDING_NAMES}
    "${DETIP_NATIVE_ROOT}/game/modding/packets/packets.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/modding_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_assets.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_read.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/worlds/level_kinds.cpp"
)
target_link_libraries(fabric_ui_check PRIVATE detip_native_core detip_native_fabric_ui detip_native_stb_image detip_render)
add_test(NAME fabric_ui_check COMMAND fabric_ui_check)
add_test(NAME fabric_ui_old_mods_check COMMAND fabric_ui_check --old-mods "${DETIP_OLD_PROJECT}/out/build/win-amd64-relwithdebinfo/mods")
set_tests_properties(fabric_ui_old_mods_check PROPERTIES SKIP_RETURN_CODE 77 DEPENDS fabric_ui_check)

# The mods' edits of a level's markers (worlds_check.cpp, docs/native_fabric_worlds.md): each kind of edit on a small level
# made here and a world of a mod's own, then the old build's copy of Pinarctic against the installed one; the second exits 77,
# skipped, without them.
add_executable(worlds_check worlds_check.cpp
    "${DETIP_NATIVE_ROOT}/game/modding/variants/variant_read.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/worlds/level_edits.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/worlds/level_kinds.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/worlds/world_file.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/worlds/world_script.cpp"
)
target_link_libraries(worlds_check PRIVATE detip_native_core detip_native_fabric detip_native_json)
add_test(NAME worlds_check COMMAND worlds_check)
add_test(NAME worlds_old_world_check COMMAND worlds_check --old-world "${DETIP_OLD_PROJECT}" "${DETIP_TEXTS_INSTALL}")
set_tests_properties(worlds_old_world_check PROPERTIES SKIP_RETURN_CODE 77 DEPENDS worlds_check)

# The mods' packets and the ground they lie on (packets_check.cpp, docs/native_fabric_packets.md): the packets read through
# the fabric, whose ground lies where as the fields change, the ground's pictures and what its shader is given. The old
# build's twelve packets are checked too where its mods are.
add_executable(packets_check packets_check.cpp
    "${DETIP_NATIVE_ROOT}/game/modding/packets/ground_drawing.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/ground_layer.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/ground_pictures.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/ground_save.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/packet_owning.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/packet_ring.cpp"
    "${DETIP_NATIVE_ROOT}/game/modding/packets/packets.cpp"
)
target_link_libraries(packets_check PRIVATE detip_native_core detip_native_platform detip_native_fabric detip_native_json detip_native_stb_image detip_render)
add_test(NAME packets_check COMMAND packets_check "${DETIP_OLD_PROJECT}/out/build/win-amd64-relwithdebinfo/mods")

# SDL GPU's ray queries, the local SDL change of docs/native_sdl_raytracing.md (rayquery_check.cpp): bottom and top level
# structures built, compacted and refitted, rays traced from a compute shader and their hits read back, with SDL's debug
# mode (the Direct3D 12 debug layer, the Vulkan validation layer when installed). It exits 77, skipped, on a device
# without hardware ray queries. Its shader is compiled for cs_6_5 DXIL and Vulkan 1.2 SPIR-V into data/ beside it.
set(DETIP_RAYQUERY_SHADER_OUT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data")
add_custom_command(
    OUTPUT "${DETIP_RAYQUERY_SHADER_OUT}/rayquery_check.dxil" "${DETIP_RAYQUERY_SHADER_OUT}/rayquery_check.spv"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${DETIP_RAYQUERY_SHADER_OUT}"
    COMMAND "${DETIP_DXC}" -T cs_6_5 -E main -HV 2021 -Fo "${DETIP_RAYQUERY_SHADER_OUT}/rayquery_check.dxil" "${CMAKE_CURRENT_SOURCE_DIR}/rayquery_check.hlsl"
    COMMAND "${DETIP_DXC}" -T cs_6_5 -E main -HV 2021 -spirv -fspv-target-env=vulkan1.2 -Fo "${DETIP_RAYQUERY_SHADER_OUT}/rayquery_check.spv" "${CMAKE_CURRENT_SOURCE_DIR}/rayquery_check.hlsl"
    DEPENDS rayquery_check.hlsl
    COMMENT "Compiling rayquery_check.hlsl (cs_6_5)"
    VERBATIM)
add_executable(rayquery_check rayquery_check.cpp "${DETIP_RAYQUERY_SHADER_OUT}/rayquery_check.dxil" "${DETIP_RAYQUERY_SHADER_OUT}/rayquery_check.spv")
target_link_libraries(rayquery_check PRIVATE detip_native_sdl3)
add_test(NAME rayquery_check_d3d12 COMMAND rayquery_check direct3d12)
add_test(NAME rayquery_check_vulkan COMMAND rayquery_check vulkan)
set_tests_properties(rayquery_check_d3d12 rayquery_check_vulkan PROPERTIES SKIP_RETURN_CODE 77)
