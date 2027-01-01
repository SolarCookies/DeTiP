#pragma once

// ui_xui_ingame_competition_params, native: the cached ui params records of the avatar finder, the judge selection and
// the competition lobby (docs/native_install.md 10.4, Misc as native records), apart from
// ui_xui_ingame_competition_types.h so the misc loader can fill them without the competition's other headers.

#include <array>
#include <cstdint>
#include <string>

namespace detip::native::ui {

// The cached ui params of the avatar finder (its scene's "aid_misc_pinata_ui_params_cached_" resource,
// aid_misc_pinata_ui_params_cached_ingameavatarfinder), the data assetManOpen gives for it (docs/native_install.md 10.4,
// Misc as native records), the json's closeDelay and markerArt: the finder's close delay and its marker art's aid (128
// bytes on the console).
struct uiAvatarFinderParams_s {
  float closeDelay;
  std::string markerArt;
};

// The cached ui params of the judge selection (aid_misc_pinata_ui_params_cached_ingamecompetitionjudgeselection), the
// data assetManOpen gives for it, the json's fields of the same names: its finish delay, pick times and the taken and
// default images' aids. The asset's four team records before them (an image, a colour and a time each) are read by no
// native reader yet and stay in the json.
struct uiJudgeSelectionParams_s {
  float finishDelay;        // +544 on the console
  float pickTime;           // +548
  float pickTime2;          // +552
  uint8_t takenImage[8];    // +560 an assetId_s
  uint8_t defaultImage[8];  // +568
};

// The accessory slots of a competitor's avatar data (and of the lobby's random avatar config).
inline constexpr uint32_t kCompetitionAccessorySlots = 6;

// The lobby's pictures, in the order its params keep their aids (from +32 on the console, 8 bytes each).
enum uiCompetitionLobbyImage_e : uint32_t {
  kLobbyImageHost = 0,     // the host's slot (and a list entry another player has taken)
  kLobbyImageFriend,       // a friend's, an offline player's or a search result's slot
  kLobbyImageAi,           // an ai player's slot (and the empty list entry)
  kLobbyImageEmptyItem,    // an empty slot's item picture
  kLobbyImageOpen,         // an open slot
  kLobbyImageInvite,       // a slot an invite is being sent from
  kLobbyImageNoPinata,     // an empty slot's pinata picture
  kLobbyImageRace,         // the race
  kLobbyImageShow,         // the show
  kLobbyImageCount,
};

// A competition type's tweak (the race's laps): whether the type has one, and its lowest and highest.
struct uiCompetitionTypeTweak_s {
  uint32_t hasTweak;
  uint32_t tweakLowest;
  uint32_t tweakHighest;
};

// A player slot's holder: its picture's aid, its outline colour (an RGBA word) and the outline's width.
struct uiCompetitionHolder_s {
  uint8_t image[8];
  uint32_t rgba;
  float strokeWidth;
};

// An ai judge's texts: the aid of its loc text and of its tag group.
struct uiCompetitionJudge_s {
  std::string textAid;
  uint8_t tagGroupAid[8];
};

// How the lobby makes a random ai pinata (XuiCompetitionLobbySlot::MakeRandomAvatarData).
struct uiCompetitionRandomConfig_s {
  float valueLow;                                         // +0
  float valueHigh;                                        // +4
  float accessoryNoneChance[kCompetitionAccessorySlots];  // +8
  uint8_t unknown_20[32];                                 // +32 read by no reader
  float variantNoneChance;                                // +64
  int32_t ranges[4][2];                                   // +68 the colour numbers' ranges (low, high)
};

// The lobby's types, places, slots and ai judges.
inline constexpr uint32_t kCompetitionLobbyTypes = 2;       // the race and the show
inline constexpr uint32_t kCompetitionLobbyPlaces = 4;
inline constexpr uint32_t kCompetitionLobbyHolders = 4;
inline constexpr uint32_t kCompetitionLobbyJudges = 47;
inline constexpr int32_t kCompetitionLobbyFirstJudge = 382;  // the tag of the first judge's record

// The cached ui params of the competition lobby (aid_misc_pinata_ui_params_cached_ingamecompetitionlobby, 6960 bytes on
// the console), the data assetManOpen gives for it, the json's fields of the same names. The console's offsets are in
// the comments. A judge's record is found by its tag: the guest reads it at data + 136 * tag - 51504, the first judge
// (tag 382) at +448.
struct uiCompetitionLobbyData_s {
  float wheelSeconds;                                                // +0 the launch wheel's turn
  uiCompetitionTypeTweak_s types[kCompetitionLobbyTypes];           // +8
  uint8_t images[kLobbyImageCount][8];                               // +32 aids
  std::string locText;                                               // +112 the aid of the lobby's loc text
  float placePoints[kCompetitionLobbyPlaces];                        // +368 the score a place adds to a pinata's
  uiCompetitionHolder_s holders[kCompetitionLobbyHolders];           // +384
  std::array<uiCompetitionJudge_s, kCompetitionLobbyJudges> judges;  // +448, 136 bytes each
  uiCompetitionRandomConfig_s randomConfig;                          // +6840
};

}  // namespace detip::native::ui
