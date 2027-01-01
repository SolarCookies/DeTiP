# The mods' windows (docs/native_fabric_ui.md): the list of mods, the content browser and the editors, drawn with Dear
# ImGui over what the fabric knows. It knows nothing of the game or the renderer: the program gives it what it needs
# (program.h), from game/modding/ui.
file(GLOB_RECURSE DETIP_NATIVE_FABRIC_UI_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_library(detip_native_fabric_ui STATIC ${DETIP_NATIVE_FABRIC_UI_SOURCES})
target_link_libraries(detip_native_fabric_ui PUBLIC detip_native_fabric detip_native_imgui detip_native_json)
# As the fabric itself is built (its CMakeLists.txt). On the files, whose options come after -Wextra.
set_source_files_properties(${DETIP_NATIVE_FABRIC_UI_SOURCES} PROPERTIES COMPILE_OPTIONS -Wno-missing-designated-field-initializers)
