// The misc loader's kinds joined (misc_kinds.h): a kind found by its name in the families' tables.

#include "assets/loaders/misc/misc_kinds.h"

namespace detip::native::assets::misc {

const MiscKind* FindMiscKind(std::string_view name) {
  using Table = std::span<const MiscKind> (*)();
  static constexpr Table kFamilies[] = {
      MiscKindsAsset, MiscKindsGameRef, MiscKindsPinata, MiscKindsPlayer, MiscKindsGarden, MiscKindsTraps, MiscKindsLive, MiscKindsAudio, MiscKindsCursor, MiscKindsCursorCamera, MiscKindsUiShop, MiscKindsUiAvatar, MiscKindsUiStarMenu, MiscKindsUiBubble, MiscKindsUiAlert, MiscKindsUiFrontend, MiscKindsUiLoadingBorder, MiscKindsUiPincam, MiscKindsUiHowTo, MiscKindsUiCompetition, MiscKindsUiBag, MiscKindsUiGuideText, MiscKindsUiButtonMenu, MiscKindsUiPartyMap, MiscKindsUiVideo, MiscKindsEntityBody, MiscKindsEntityCocoon, MiscKindsEntityStore, MiscKindsEntityCredits, MiscKindsEntityAchievements, MiscKindsEntityMate, MiscKindsEntityRace, MiscKindsTable, MiscKindsSupportSweet, MiscKindsSupportAnimal, MiscKindsSupportLabel, MiscKindsSupportFight, MiscKindsSupportObstacles, MiscKindsSupportAvatar, MiscKindsChallenge, MiscKindsAward, MiscKindsPinataScript, MiscKindsStrategy, MiscKindsWeather, MiscKindsBif,
  };
  for (const Table family : kFamilies) {
    for (const MiscKind& kind : family()) {
      if (kind.name == name) {
        return &kind;
      }
    }
  }
  return nullptr;
}

}  // namespace detip::native::assets::misc
