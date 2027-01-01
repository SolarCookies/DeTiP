#pragma once

// debug load garden, native only: the --load-garden option: the program opens a saved garden by itself, from the title
// straight into it, without the player going through the title and the garden rings. Going on from a replay's checkpoint
// asks for it (game/replay, docs/native_replay.md), and a route or a test can. It changes nothing about how a garden is
// loaded: the title is passed as a press of start passes it, the profile is loaded, and the front end controller then
// loads the garden as it does one chosen on the Saved Gardens ring.
//
// It is an option of the table in debug_options.h, so a recording of such a run keeps it and its replay does the same.
// The garden is asked for once: back at the title afterwards, everything is the player's again. When the garden cannot
// be opened (it is gone, or the profile cannot save), the log says so and the front end stays up as usual.

#include <string_view>

#include "platform/platform_win32.h"

namespace detip::native::debug {

// The garden to open, by the name of its save's content folder ("pinsav1_2918511085_3636617142"). False for no name.
bool debugLoadGardenConfigure(std::string_view content);

// Whether a garden is still to be opened.
bool debugLoadGardenWanted();

// Whether the title is to be passed now: true once for each garden asked for, so a profile that does not load leaves the
// title to the player.
bool debugLoadGardenTakeTitle();

// The garden's save looked for among the user's saves, as the Saved Gardens ring lists them. Asked once a frame while it
// is still kLooking.
enum class LoadGardenSearch { kLooking, kFound, kMissing };
LoadGardenSearch debugLoadGardenFind(platform::ContentData_s& save);

// Whether the garden asked for is a Just for Fun one, which its content's name says.
bool debugLoadGardenIsJustForFun();

// The garden is no longer asked for: it is being opened, or it cannot be (`why`, for the log; empty when it is).
void debugLoadGardenDone(std::string_view why);

}  // namespace detip::native::debug
