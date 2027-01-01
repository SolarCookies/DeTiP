# The fabric (docs/native_fabric.md): the library that finds, checks and loads mods. It knows nothing of the game: what
# mods can use is declared to it (content/content.h, game_api.h), from game/modding.
file(GLOB_RECURSE DETIP_NATIVE_FABRIC_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
# Its windows are a library of their own (ui/CMakeLists.txt), as they need Dear ImGui and nothing else here does.
list(FILTER DETIP_NATIVE_FABRIC_SOURCES EXCLUDE REGEX "/fabric/ui/")
add_library(detip_native_fabric STATIC ${DETIP_NATIVE_FABRIC_SOURCES})
target_link_libraries(detip_native_fabric PUBLIC detip_native_options detip_native_json PRIVATE detip_native_lua detip_native_tomlplusplus)
# What mods can use is declared by naming the fields that matter, {.path = "TiP/Packet", .help = "..."}, the rest being
# left at their defaults, which this warning is about.
target_compile_options(detip_native_fabric PUBLIC -Wno-missing-designated-field-initializers)

add_subdirectory(ui)
