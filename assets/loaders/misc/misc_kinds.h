#pragma once

// The misc loader's kinds (docs/native_install.md 10.4, Misc as native records): for each kind the installer's misc
// converter names (its "kind" in the json, install/converters/misc.cpp), the function that fills the kind's
// native record from the asset's fields by name and gives it as the asset's data. The kinds are kept a file a record
// header beside this header (misc_cursor.cpp, misc_garden.cpp and the rest, so that headers that cannot meet stay
// apart), each with its table; misc_kinds.cpp joins the tables. A kind no table names is given as the generic record
// (asset::assetMiscRecord_s).
//
// Adding a kind: its record beside the module that reads it, a fill function and a line in its family's table, the
// kind's layout in the converter's table (its fields named as the record's members), and its reading in
// tests/misc_check.cpp.

#include <span>
#include <string>
#include <string_view>

#include "assets/loaders/loader.h"
#include "assets/loaders/misc_records.h"

namespace detip::native::assets::misc {

// Fills the kind's record from the fields and gives it (records::Fields::Give); false with *problem when a field is
// missing or does not fit.
using MiscFill = bool (*)(records::Fields& fields, const LoadRequest& request, Loaded& out, std::string* problem);

struct MiscKind {
  std::string_view name;  // the json's "kind"
  MiscFill fill;
};

// The kind of that name, or null.
const MiscKind* FindMiscKind(std::string_view name);

// The families' tables, a file each (misc_<family>.cpp), apart so that the game headers each includes stay apart.
std::span<const MiscKind> MiscKindsAsset();
std::span<const MiscKind> MiscKindsGameRef();
std::span<const MiscKind> MiscKindsPinata();
std::span<const MiscKind> MiscKindsPlayer();
std::span<const MiscKind> MiscKindsGarden();
std::span<const MiscKind> MiscKindsTraps();
std::span<const MiscKind> MiscKindsLive();
std::span<const MiscKind> MiscKindsAudio();
std::span<const MiscKind> MiscKindsCursor();
std::span<const MiscKind> MiscKindsCursorCamera();
std::span<const MiscKind> MiscKindsUiShop();
std::span<const MiscKind> MiscKindsUiAvatar();
std::span<const MiscKind> MiscKindsUiStarMenu();
std::span<const MiscKind> MiscKindsUiBubble();
std::span<const MiscKind> MiscKindsUiAlert();
std::span<const MiscKind> MiscKindsUiFrontend();
std::span<const MiscKind> MiscKindsUiLoadingBorder();
std::span<const MiscKind> MiscKindsUiPincam();
std::span<const MiscKind> MiscKindsUiHowTo();
std::span<const MiscKind> MiscKindsUiCompetition();
std::span<const MiscKind> MiscKindsUiBag();
std::span<const MiscKind> MiscKindsUiGuideText();
std::span<const MiscKind> MiscKindsUiButtonMenu();
std::span<const MiscKind> MiscKindsUiPartyMap();
std::span<const MiscKind> MiscKindsUiVideo();
std::span<const MiscKind> MiscKindsEntityBody();
std::span<const MiscKind> MiscKindsEntityCocoon();
std::span<const MiscKind> MiscKindsEntityStore();
std::span<const MiscKind> MiscKindsEntityCredits();
std::span<const MiscKind> MiscKindsEntityAchievements();
std::span<const MiscKind> MiscKindsEntityMate();
std::span<const MiscKind> MiscKindsEntityRace();
std::span<const MiscKind> MiscKindsTable();
std::span<const MiscKind> MiscKindsSupportSweet();
std::span<const MiscKind> MiscKindsSupportAnimal();
std::span<const MiscKind> MiscKindsSupportLabel();
std::span<const MiscKind> MiscKindsSupportFight();
std::span<const MiscKind> MiscKindsSupportObstacles();
std::span<const MiscKind> MiscKindsSupportAvatar();
std::span<const MiscKind> MiscKindsChallenge();
std::span<const MiscKind> MiscKindsAward();
std::span<const MiscKind> MiscKindsPinataScript();
std::span<const MiscKind> MiscKindsStrategy();
std::span<const MiscKind> MiscKindsWeather();
std::span<const MiscKind> MiscKindsBif();

}  // namespace detip::native::assets::misc
