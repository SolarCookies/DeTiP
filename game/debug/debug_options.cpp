// debug options, native only: the test options that change what the game does, in one table (debug_options.h).

#include "game/debug/debug_options.h"

#include <algorithm>
#include <array>
#include <charconv>

#include "game/budget/budget_dump.h"
#include "game/debug/debug_action.h"
#include "game/debug/debug_camera.h"
#include "game/debug/debug_compete.h"
#include "game/debug/debug_crate.h"
#include "game/debug/debug_cursor.h"
#include "game/debug/debug_disintegrate.h"
#include "game/debug/debug_drop.h"
#include "game/debug/debug_harm.h"
#include "game/debug/debug_load_garden.h"
#include "game/debug/debug_meal.h"
#include "game/debug/debug_packet.h"
#include "game/debug/debug_plant.h"
#include "game/debug/debug_prop.h"
#include "game/debug/debug_records.h"
#include "game/debug/debug_romance.h"
#include "game/debug/debug_spawn.h"
#include "game/debug/debug_splash.h"
#include "game/debug/debug_strategy.h"
#include "game/debug/debug_time.h"
#include "game/debug/debug_watch.h"
#include "game/debug/debug_wear.h"
#include "game/tags/tags_save.h"
#include "platform/platform_input.h"
#include "platform/platform_log.h"

namespace detip::native::debug {

namespace {

struct Option {
  debugOptionHelp_s help;
  bool (*apply)(std::string_view value);
  std::string_view unread;  // the warning's end when the value does not read
  bool restartsWithClock;
};

// --script-pad <0 to 3>: the pad the input script presses from now on.
bool ScriptPadConfigure(std::string_view value) {
  uint32_t user = 0;
  const std::from_chars_result read = std::from_chars(value.data(), value.data() + value.size(), user);
  if (read.ec != std::errc() || read.ptr != value.data() + value.size() || user >= platform::input::kPadCount) {
    return false;
  }
  platform::input::SetScriptPadUser(user);
  return true;
}

constexpr std::array kOptions = {
    Option{{"--spawn-pinata", "<species>:<second>[:resident],...", "A visitor of a species asked of the garden, from an entry point as usual (\"worm:120,135:150\"); with :resident it becomes one once it is in the garden."}, debugSpawnConfigure, "not species, colons and seconds with commas between; no visitor is asked for", true},
    Option{{"--cursor-to", "<second>:<tag>[:resident],...", "The cursor put on the avatar of a tag closest to it (\"300:1073,350-360:65:resident\")."}, debugCursorConfigure, "not seconds, colons and tags with commas between; the cursor is not moved", false},
    Option{{"--cursor-at", "<second>:<x>:<z>,...", "The cursor put over a point of the ground (\"205:31.5:-39\")."}, debugCursorAtConfigure, "not seconds and points (x:z) with commas between; the cursor is not moved", false},
    Option{{"--plant-seed", "<second>:<tag>,...", "The seed of a tag closest to the cursor planted where it lies (\"300:444\")."}, debugPlantConfigure, "not seconds, colons and tags with commas between; no seed is planted", false},
    Option{{"--place-prop", "<second>:<tag>[:<x>:<z>],...", "A garden item of a tag made at the cursor, or that far from it (\"40:730:60:0\")."}, debugPropConfigure, "not seconds, colons, tags and offsets with commas between; no prop is placed", false},
    Option{{"--pour-packet", "<second>:<packet>:<x>:<z>:<radius>,...", "A packet poured round a point of the ground (\"120:ModelProbe/RedSand:0:0:20\")."}, debugPacketConfigure, "not seconds, packets, points and radii with colons and commas between; nothing is poured", false},
    Option{{"--garden-time", "<second>:<hour>,...", "The garden's clock put at an hour of the day (\"110:18.5\")."}, debugTimeConfigure, "not seconds, colons and hours of the day with commas between; the clock is not set", false},
    Option{{"--title-time", "game|day|night|<hour>", "The time of day the title screen starts at; game, its noon, without it."}, debugTitleTimeConfigure, "not game, day, night or an hour of the day; the title keeps the game's time", false},
    Option{{"--romance", "<second>:<tag>,...", "Two grown residents of a tag start a romance (\"130:19\")."}, debugRomanceConfigure, "not seconds, colons and tags with commas between; no romance is started", false},
    Option{{"--disintegrate", "<second>:<tag>,...", "The avatar of a tag nearest the cursor breaks up, as a pinata packed into a crate does (\"130:135\")."}, debugDisintegrateConfigure, "not seconds, colons and tags with commas between; none is made", false},
    Option{{"--reconstruct", "<second>:<tag>,...", "The animal of a tag nearest the cursor falls to pieces and reforms (\"130:65\")."}, debugReconstructConfigure, "not seconds, colons and tags with commas between; none is made", false},
    Option{{"--meal", "<second>:<tag>:<food tag>,...", "A food put down before a resident of a tag, which is sent to eat it (\"20:96:1619\")."}, debugMealConfigure, "not seconds, colons and tags with commas between; none is served", false},
    Option{{"--wear", "<second>:<tag>:<accessory tag>,...", "An accessory given to every animal of a tag, 0 to take all off (\"5:65:2007\")."}, debugWearConfigure, "not seconds, colons and tags with commas between; no accessory is given", false},
    Option{{"--harm", "<second>:<tag>:<harm>,...", "Every animal of a tag made ill (sick), sent into a fight with one of another tag (fight:<tag>), or asked whether a ruffian may go for it (ruffian) (\"20:96:sick,30:96:fight:60\")."}, debugHarmConfigure, "not seconds, colons, tags and harms with commas between; none is done", false},
    Option{{"--records", "<second>:<tag>,...", "The player given a species' Master Romancer award and its three variants (\"5:96\"); with list in the tag's place, the log says which of them the player has (\"5:list\")."}, debugRecordsConfigure, "not seconds, colons and species' tags with commas between; none is given", false},
    Option{{"--strategy", "<second>:<tag>:<strategy>,...", "The animal of a tag nearest the cursor starts a strategy, a mod's by its key or the game's by its name (\"130:96:flowerlover:Behaviour/VisitFlowers\")."}, debugStrategyConfigure, "not seconds, colons, tags and strategy names with commas between; none is started", false},
    Option{{"--watch-pinata", "<tag>:<seconds>,...", "Where every animal of a tag is and what it does, logged that often, 0 for every frame (\"33:0.5\")."}, debugWatchConfigure, "not tags, colons and seconds with commas between; none is watched", false},
    Option{{"--water-splash", "<second>:<size>,...", "The game's water splash made at the cursor (\"80:1\")."}, debugSplashConfigure, "not seconds, colons and sizes with commas between; none is made", false},
    Option{{"--camera-tool", "<second>,...", "The cursor takes out the camera (\"120\")."}, debugCameraToolConfigure, "not seconds with commas between; the camera is not taken out", false},
    Option{{"--compete", "<second>:<tag>,...", "The resident of a tag nearest the cursor is entered in a competition (\"120:19\")."}, debugCompeteConfigure, "not seconds, colons and tags with commas between; none is entered", false},
    Option{{"--give-crate", "[<second>:]<kind>:<tag>:<count>,...", "A crate put into the post office's Received Crates; the kinds are returned, self and mystery (\"100:returned:65:1\")."}, debugCrateConfigure, "not kinds, tags and counts (after an optional second) with colons and commas between; no crate is given", false},
    Option{{"--drop-file", "<second>:<path>", "A file dropped on the window, as the player drops a picture (\"120:C:/pictures/a.png\")."}, debugDropConfigure, "not a second, a colon and a path; nothing is dropped", false},
    Option{{"--tool", "<second>:<tool>[:<level>],...", "The cursor takes out a tool: cursor, can, spade, packet, fertiliser, bag, stick or camera (\"120:spade,200:can:2\")."}, debugToolConfigure, "not seconds, colons and tools (and levels) with commas between; no tool is taken out", false},
    Option{{"--action", "<second>:<action>[:<tag>],...", "An action pressed as a button menu slot presses it, by the ability's number, on the cursor's tool or the avatar of a tag (\"130:34,160:7:65\")."}, debugActionConfigure, "not seconds, colons and actions (and tags) with commas between; nothing is pressed", false},
    Option{{"--budget-fill", "<second>:<tag>,...", "As many of a tag as the garden budget lets in added to its counts, then the refusal logged (\"130:62\")."}, budget::budgetFillConfigure, "not seconds, colons and tags with commas between; nothing is added", false},
    Option{{"--budget-type", "<second>:<type>,...", "The garden's budget type set, as the settings' Budgets page sets it (\"130:large\")."}, budget::budgetTypeConfigure, "not seconds, colons and types with commas between; the type is not set", false},
    Option{{"--budget-journal", "<second>", "The journal opened at its garden space page."}, budget::budgetJournalConfigure, "not a second; the journal is not opened", false},
    Option{{"--load-garden", "<save folder>", "A saved garden opened straight from the title, by its save's folder (\"pinsav1_2918511085_3636617142\")."}, debugLoadGardenConfigure, "no garden is named; none is opened", false},
    Option{{"--script-pad", "0 to 3", "The pad the --input script presses."}, ScriptPadConfigure, "not 0 to 3; the script keeps its pad", false},
    Option{{"--tags-forget", "<key>,...", "Tag keys every load treats as missing, as if their mod were taken away (\"tip:bispotti\")."}, tags::ForgetKeys, "a key is not namespace:name; no key is forgotten past it", false},
};

const Option* Find(std::string_view name) {
  const auto it = std::find_if(kOptions.begin(), kOptions.end(), [name](const Option& option) { return option.help.name == name; });
  return it != kOptions.end() ? &*it : nullptr;
}

}  // namespace

bool debugOptionChangesGame(std::string_view name) {
  return Find(name) != nullptr;
}

bool debugOptionApply(std::string_view name, std::string_view value) {
  const Option* option = Find(name);
  if (option == nullptr) {
    return false;
  }
  if (!option->apply(value)) {
    platform::LogWarn("{} {}: {}", name, value, option->unread);
    return false;
  }
  return true;
}

bool debugOptionRestartsWithClock(std::string_view name) {
  const Option* option = Find(name);
  return option != nullptr && option->restartsWithClock;
}

std::vector<debugOptionHelp_s> debugOptionsHelp() {
  std::vector<debugOptionHelp_s> help;
  for (const Option& option : kOptions) {
    help.push_back(option.help);
  }
  return help;
}

std::vector<debugOption_s> debugOptionsInOrder(const std::vector<debugOption_s>& given) {
  std::vector<debugOption_s> options;
  for (const Option& option : kOptions) {
    const auto last = std::find_if(given.rbegin(), given.rend(), [&option](const debugOption_s& one) { return one.first == option.help.name; });
    if (last != given.rend() && !last->second.empty()) {
      options.push_back(*last);
    }
  }
  return options;
}

}  // namespace detip::native::debug
