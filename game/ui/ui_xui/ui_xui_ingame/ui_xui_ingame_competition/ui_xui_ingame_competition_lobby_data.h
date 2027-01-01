#pragma once

// ui_xui_ingame_competition_lobby_data, native: the competition lobby's ui params (uiCompetitionLobbyData_s,
// ui_xui_ingame_competition_params_types.h) as the lobby, its slots, the race and the judge talk read them. The original
// reads each word inline at its offset in the asset; these name what it reads.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_params_types.h"

namespace detip::native::ui {

struct uiCompetitionLobby_s;

// The launch wheel's turn in seconds.
float uiCompetitionLobbyDataGetWheelSeconds(const uiCompetitionLobbyData_s* data);

// A competition type's tweak (0 the race, 1 the show): whether it has one, its lowest and highest; and the tweak a show
// starts with (the show's lowest, +24 on the console).
uint32_t uiCompetitionLobbyDataGetTypeHasTweak(const uiCompetitionLobbyData_s* data, uint32_t type);
uint32_t uiCompetitionLobbyDataGetTypeTweakLowest(const uiCompetitionLobbyData_s* data, uint32_t type);
uint32_t uiCompetitionLobbyDataGetTypeTweakHighest(const uiCompetitionLobbyData_s* data, uint32_t type);
uint32_t uiCompetitionLobbyDataGetShowTweak(const uiCompetitionLobbyData_s* data);

// The aid of one of the lobby's pictures.
const uint8_t* uiCompetitionLobbyDataGetImage(const uiCompetitionLobbyData_s* data, uiCompetitionLobbyImage_e image);

// The aid of the lobby's loc text.
const char* uiCompetitionLobbyDataGetLocText(const uiCompetitionLobbyData_s* data);

// A player slot's holder (0 to 3).
const uiCompetitionHolder_s* uiCompetitionLobbyDataGetHolder(const uiCompetitionLobbyData_s* data, uint32_t index);

// How a random ai pinata is made.
const uiCompetitionRandomConfig_s* uiCompetitionLobbyDataGetRandomConfig(const uiCompetitionLobbyData_s* data);

// An ai judge's loc text aid and tag group aid, by the judge's tag. A tag outside the judges' records (the original
// reads whatever lies at its offset) gives an empty text and a zero aid.
const char* uiCompetitionLobbyDataGetJudgeTextAid(const uiCompetitionLobbyData_s* data, uint32_t judge);
const uint8_t* uiCompetitionLobbyDataGetJudgeTagGroupAid(const uiCompetitionLobbyData_s* data, uint32_t judge);

// The lobby's own reads of its params (its +1040): the score each place adds to a pinata's (the race's results), and a
// judge's loc text aid (the judge talk).
const float* CompetitionLobbyGetPlacePoints(const uiCompetitionLobby_s* lobby);
const char* CompetitionLobbyGetJudgeTexts(const uiCompetitionLobby_s* lobby, uint32_t tag);

// The show's read of its params: the tag group aid of the judge a round has (the judge selection's choice, an index into
// the judges' records; the guest reads +576 + 136 * index), a zero aid outside the records.
const uint8_t* CompetitionLobbyGetRoundJudgeTagGroupAid(const uiCompetitionLobby_s* lobby, int32_t index);

}  // namespace detip::native::ui
