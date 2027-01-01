#pragma once

// modding, native only: the seam between the fabric (fabric, which loads mods and knows nothing of the game) and
// the game (docs/native_fabric.md, The game's side). It finds the mods folder, has every feature say what mods may make,
// loads the mods before the game's main runs, and ticks them at one place of the frame.
//
//   --mods <folder>   the folder the mods are in; `mods` beside the program when it isn't given
//   --mods off        no mods
//
// Without an enabled mod nothing is loaded and the game runs as it does without this module.

#include <filesystem>
#include <string>
#include <string_view>

namespace detip::native::modding {

// The options the mods' modules read from the command line themselves; app/app_options.cpp lists them with the rest.
inline constexpr std::string_view kModsOption = "--mods";                 // above
inline constexpr std::string_view kModsUiOption = "--mods-ui";            // ui/ui_test.h
inline constexpr std::string_view kWearVariantOption = "--wear-variant";  // variants/variant_test_wear.h

// Loads the mods and prepares the features (modding_features.h). Once, after the platform, the settings and the asset
// service are up and before the game's main (app::appInstallNativeTables). Main thread.
void Start();
// Drops the mods' scripts and avatars. Main thread, after the game's main loop.
void Stop();

// The folder the mods are in, whether or not it is there: the command line's, and the usual one for `--mods off` too.
std::filesystem::path ModsFolder();

// Whether a mod is loaded.
bool Active();

// The mods' step of the frame: before the scenes and their actors tick, whether or not the frame is drawn. `seconds` is
// the length the game steps by (glTickerWorkspace_s::secs), which a replay repeats. Main thread.
void Tick(float seconds);

// The loaded mods' identity as text ("0f3a1c...", fabric/mod_set.h), empty when nothing the mods have can change what
// the game does: what a recording, a session and a save compare.
std::string Identity();

}  // namespace detip::native::modding
