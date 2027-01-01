// player_title, native: the title of a player's category (stage 1 game/player/player_title.cpp), from the level titles
// asset.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/loc/loc.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"

namespace detip::native::player {

namespace {

constexpr char kNameFormat[] = "%s%d";                 // 0x8210ED64
constexpr char kCategoryTitlePrefix[] = "categorytitle_";  // 0x8213C098
constexpr char kPlayerTag[] = "player";                // 0x8213C0A8
constexpr uint32_t kTitleNameSize = 20;                // the static name buffer at 0x83EB1958
constexpr uint32_t kMangledSize = 256;

}  // namespace

// The open level titles asset (Me_285.levelTitles, 0x83DBED88).
Ptr<const loc::locText_s>* playerTitleGetLevelTitles() {
  static Ptr<const loc::locText_s>* const titles = New<Ptr<const loc::locText_s>>();
  return titles;
}

// playerTitleGetTextForCategory(category, text, size): the text of tag "player" mangled with "categorytitle_<category>"
// into text, or 0 when the asset has none. The original formats the name into a static 20 byte buffer.
int32_t playerTitleGetTextForCategory(uint32_t category, char16_t* text, uint32_t size) {
  static char name[kTitleNameSize];
  libcmt::sprintf_s(name, kTitleNameSize, kNameFormat, kCategoryTitlePrefix, category);
  char tag[kMangledSize];
  loc::meMangleTagName(kPlayerTag, name, tag, kMangledSize);
  return loc::meGetStringFromTagInOpenAsset(*playerTitleGetLevelTitles(), tag, text, size, 0);
}
DETIP_NATIVE(sub_825332B0, playerTitleGetTextForCategory);

}  // namespace detip::native::player
