#pragma once

// settings refs, native only: the capture of the settings comparison's reference pictures (settings_preview.h,
// docs/native_settings.md). A route's step "option --settings-refs <folder>|<option>,<option>,..." (app/main.cpp)
// takes each listed graphics option at each of its values in the scene the route shows: the value handed to the
// renderer (settingsApplyGraphicsPreview, as the comparison does), held some frames, the scene read back as the UI pass
// begins (no HUD), its middle 16:9 cut (enlarged as the comparison enlarges the option) and written to <folder> as a
// JPEG named by settingsPreviewRefFile. The route tests/routes/settings_refs.txt takes them all; the pictures
// are kept in data/settings_refs and copied beside the program by the build. Not part of the original game.
//
// Only what is drawn changes, never a setting or the simulation, so the route's run plays as it would without it.

#include <string_view>

namespace detip::native::settings {

// Queues the capture of `value` ("<folder>|<option>,<option>"; an option's name with or without "graphics."). False
// when it does not read; nothing is taken then.
bool settingsRefsConfigure(std::string_view value);

// Once a frame on the thread that draws the PC settings (settingsScreenFrame): the capture's next step, if one is queued.
void settingsRefsFrame();

}  // namespace detip::native::settings
