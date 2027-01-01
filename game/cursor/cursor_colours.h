#pragma once

// cursor colours, native only: the player's cursor colours, stage 1's modding/cursor_colours (docs/modding.md, Cursor
// colours; docs/native_settings.md, The Cursor page). The cursor's ring is two tokens of eight wedges, half a wedge apart:
// the marker's cursor token (ring 0, red topped as the game ships it) and its carrier token (ring 1, yellow topped).
// Each wedge is drawn as two models: its top in the wedge's colour, which the game's appearances set and blend toward,
// and its base in the token's player colour, one for the whole token.
//
// A look gives every one of the 32 parts its own colour. The player's look is the settings under [cursor]
// (settings::kCursorColourMode, kCursorColoursBasic, kCursorColoursAdvanced): the game's own, Basic (the yellow wedges'
// tops, the red wedges' tops and every base) or Advanced (each wedge's top and base). It shows on the box's own
// cursors, not a couch partner's: its tops while the game shows the plain cursor (no tool, or its `cursor` appearance),
// put into the wedges' target colours keeping each colour's alpha byte, so the game blends to them as to its own; its
// bases always, as the game's player colour is, put in per wedge as the token's draw draws each base model, which the
// game cannot. The game's other appearances (tools, packets, the shops) keep their tops.
//
// A mod's avatar with a TiP/CursorColour component has a look of its own (modding/avatars/cursor_colour.h), which shows in
// place of the player's while the cursor targets the avatar, on the plain cursor or over a tool's tops too.
//
// Stage 1 also sends each player's look to the other boxes of a co-op game; the native program has no co-op.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::cursor {

struct cursorInst_s;

inline constexpr uint32_t kCursorColourRings = 2;
inline constexpr uint32_t kCursorColourWedges = 8;

// 0xRRGGBB00: the alpha byte is the game's.
using CursorColours = std::array<std::array<uint32_t, kCursorColourWedges>, kCursorColourRings>;

struct CursorLook {
  CursorColours top{};
  CursorColours base{};

  bool operator==(const CursorLook&) const = default;
};

// How the player's look is set: the game's own, three colours, or all 32.
enum class CursorColourMode : int32_t { kGame = 0, kBasic = 1, kAdvanced = 2 };

// The three colours of Basic: ring 1's tops, ring 0's tops and every base.
struct CursorBasic {
  uint32_t ring1Top = 0;
  uint32_t ring0Top = 0;
  uint32_t base = 0;
};

// The game's own colours for player 1 (its `cursor` appearance and its first player colour).
CursorBasic cursorColoursGameBasic();
CursorLook cursorColoursGameLook();
CursorLook cursorColoursFromBasic(const CursorBasic& basic);

// The settings' texts: Basic as "RRGGBB,RRGGBB,RRGGBB", Advanced as 32 of them, ring 0's tops, its bases, then ring 1's.
// The mode as "game", "basic" or "advanced".
std::optional<CursorBasic> cursorColoursParseBasic(std::string_view text);
std::string cursorColoursFormatBasic(const CursorBasic& basic);
std::optional<CursorLook> cursorColoursParseAdvanced(std::string_view text);
std::string cursorColoursFormatAdvanced(const CursorLook& look);
std::string_view cursorColoursModeText(CursorColourMode mode);

// What the settings file may hold for each (an empty colour list is the game's colours).
bool cursorColoursAcceptsBasic(std::string_view text);
bool cursorColoursAcceptsAdvanced(std::string_view text);

// The settings as they are now, and set (settingsSet, so a recording keeps the change), for the Cursor page. A Basic or
// Advanced text that does not read gives the game's colours. A mode first chosen starts from what shows now: Basic from
// the game's colours, Advanced from Basic's.
CursorColourMode cursorColoursMode();
CursorBasic cursorColoursBasic();
CursorLook cursorColoursAdvanced();
void cursorColoursSetMode(CursorColourMode mode);
void cursorColoursSetBasic(const CursorBasic& basic);
void cursorColoursSetAdvanced(const CursorLook& look);

// A setting under [cursor] changed (settings.cpp): the look is worked out again, and shown on the cursors at the
// garden's next frame.
void cursorColoursSettingsChanged();

// Each frame of a garden being played (generator2GeneratorTick): after a change, the game's appearance is put on again
// for the garden's own cursor, which shows the look as it is now.
void cursorColoursGardenTick(garden::gardenMain_s* gardenMain);

// cursor_meSetAppearanceForTarget, before the tool picks its appearance: the name it picks is noted again.
void cursorColoursAppearanceBegin();
// meCursorToolSelectLiveBasedActiveColour: the appearance the tool picked.
void cursorColoursAppearancePicked(const char* name);
// cursor_meSetAppearanceForTarget, after the marker took the appearance for the target (shown: it set the colours): on the
// box's own cursor the target's own tops replace the game's, or on the plain cursor the player's.
void cursorColoursAppearanceSet(cursorInst_s* cursor, const avatar::avatarInst_s* target, bool shown);

// entityAvatarPinataCursor_meInstDraw: the bases of a token's eight wedges in the player's look, when it shows one;
// none for the game's player colour. Any thread.
std::optional<std::array<uint32_t, kCursorColourWedges>> cursorColoursTokenBases(const avatar::avatarInst_s* token);

}  // namespace detip::native::cursor
