#pragma once

// settings preview, native only: the PC settings' comparison of a graphics option (docs/native_settings.md, Comparing a
// graphics option). While it is open the focused option's value as set and another of its values are each drawn into
// the player's own frame, read back and shown side by side with a divider between them.
//
// Two ways, by when the renderer reads the option:
//
// * Live, for the options the draw builders read as they make a frame (Grass Layers, Fur Layers, LOD Distance, Fur LOD
//   Distance, Bloom, Depth of Field, Fur Physics, Membrane Motion, Screen Effects): frames take turns, one drawn as set
//   and the next at the other value, and each is read back, so both halves move with the game.
// * Still, for the options the renderer reads as it records a frame or that make resources (Shadow Resolution, Anti
//   aliasing, Renderer): the other value is held for a few frames, one frame read back, the setting's put back and one
//   read again, and the two pictures are kept.
//
// Only what is drawn changes (settingsApplyGraphicsPreview), never a setting or the simulation, and nothing runs while
// the comparison is shut.
//
// Beside the player's own scene, an option can show reference pictures: the same option at each of its values in a
// scene chosen to show it (a close furry pinata for the fur options, a wide garden for the rest), taken by the capture
// (settings_refs.h) and shipped with the program in data/settings_refs. A switch on the comparison (the right stick's
// press, R, or a click on it) changes between Reference and Your scene; the options a player's scene often shows little
// of open on Reference.

#include <string>
#include <string_view>

#include <imgui.h>

namespace detip::native::settings {

class Canvas;

// Whether the setting `name` has a comparison on this PC (a greyed option has none).
bool settingsPreviewHas(std::string_view name);

// Once a frame while the PC settings are open, on the thread that draws them, after the frame's scene is built: the
// comparison of the option `name`, or none (empty), which puts every option back as set.
void settingsPreviewFrame(std::string_view name);

// The frame as set, over the game behind the screen, while frames take turns (so the turns do not flicker behind it).
void settingsPreviewDrawBehind(Canvas& canvas);

// The comparison in the box `min` to `max` (720 line units): the two pictures with the divider, their values' names, and
// the divider moved by the pointer dragging it or the right stick.
void settingsPreviewDraw(Canvas& canvas, const ImVec2& min, const ImVec2& max);

// A graphics option's reference picture at a value: its file in the program's data/settings_refs (the option's name
// without "graphics.", two underscores and the value, letters, digits and underscores only, as a JPEG).
std::string settingsPreviewRefFile(std::string_view name, std::string_view value);

// How far an option's pictures are enlarged about their middle (3 for anti-aliasing, so the steps along an edge show; 1
// for the rest). A reference picture is taken already enlarged.
float settingsPreviewZoom(std::string_view name);

}  // namespace detip::native::settings
