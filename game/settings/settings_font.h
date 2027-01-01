#pragma once

// settings font, native only: the game's own font as an ImGui font, for the program's screens drawn in the game's look
// (settings_screen.h), as stage 1 drew its native screens with it (tip_font.cpp).
//
// The face is the European font the game's UI draws with: the TrueType font the installer traced from the strike
// (aid_fontcachesbm_pinata_english, docs/native_fonts.md), which ImGui's own TrueType loader reads. Its line (ascender
// to descender) is the strike's line of 47, so a size is pixels a line, as the strike's was.

struct ImFont;
struct ImFontAtlas;

namespace detip::native::settings {

// The font added to the atlas at `size` pixels (any size draws sharp: glyphs are made at the size drawn). Null (logged)
// when the install has no such font.
ImFont* settingsFontAdd(ImFontAtlas* atlas, float size);

}  // namespace detip::native::settings
