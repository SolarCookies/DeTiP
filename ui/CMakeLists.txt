# detip_native_ui: the UI runtime's core (docs/native_progress_ui_runtime.md), what XUI was to the game: the handle
# table, the classes and objects, messages, the element tree, scenes and their navigation, timelines, input and the
# resource transports. The game's XUI layer calls it through the ui service functions game/ui/ui_xui/ui_xui_pending.h
# declares, so it builds on the game's headers and is linked beside the game's library.

add_library(detip_native_ui STATIC
    ui_access.cpp
    ui_drawing.cpp
    ui_drawing.h
    ui_elements.cpp
    ui_html.cpp
    ui_html.h
    ui_input.cpp
    ui_lists.cpp
    ui_objects.cpp
    ui_render.cpp
    ui_runtime.h
    ui_scene_data.cpp
    ui_scenes.cpp
    ui_slider.cpp
    ui_tabscene.cpp
    ui_text.cpp
    ui_timelines.cpp
    ui_wide.cpp
    ui_wide.h
)
target_link_libraries(detip_native_ui PUBLIC detip_native_core detip_native_platform PRIVATE detip_native_json detip_render)
