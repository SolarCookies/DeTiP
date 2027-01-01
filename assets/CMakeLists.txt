# detip_native_assets: the native asset service (assets.h, docs/native_install.md, Adding an asset type). It reads the
# installed index and hands each asset's installed file to the loader of its type. The loaders are globbed, so a new
# type is a new file under loaders/ and a line in loaders/loaders.cpp. The misc loader's kinds are a file a module
# family under loaders/misc/; the objparams loader's member tables a file a group of module headers under
# loaders/objparams/ (written by tools/detip/objparams_records/gen.py). authored/ reads an author's own model and writes it
# as the game's (docs/native_fabric_models.md).

file(GLOB DETIP_NATIVE_ASSET_LOADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/loaders/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/loaders/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/loaders/misc/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/loaders/misc/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/loaders/objparams/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/loaders/objparams/*.h")
file(GLOB DETIP_NATIVE_AUTHORED CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/authored/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/authored/*.h")

add_library(detip_native_assets STATIC
    asset_cache.cpp
    asset_cache.h
    asset_content.cpp
    asset_content.h
    asset_csv.cpp
    asset_csv.h
    asset_index.cpp
    asset_index.h
    asset_made.cpp
    asset_made.h
    asset_made_store.h
    asset_read_ahead.cpp
    asset_read_ahead.h
    asset_service.cpp
    asset_shelf.cpp
    asset_shelf.h
    asset_stats.cpp
    asset_stats.h
    asset_workers.cpp
    asset_workers.h
    assets.h
    ${DETIP_NATIVE_ASSET_LOADERS}
    ${DETIP_NATIVE_AUTHORED}
)
# The loaders build the game's own structs (game/db, game/stats and the rest), so the service links the game's library;
# the game's asset system calls back into the service through game/asset/asset_pending.h.
target_link_libraries(detip_native_assets PUBLIC detip_native_core detip_native_platform PRIVATE detip_native_game detip_native_json detip_native_xxhash)
