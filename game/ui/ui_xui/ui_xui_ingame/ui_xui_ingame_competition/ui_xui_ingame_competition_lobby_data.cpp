// ui_xui_ingame_competition_lobby_data, native: see the header.

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_data.h"

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_types.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kTypeShow = 1;

// A judge's record by its tag, null outside the records.
const uiCompetitionJudge_s* JudgeOf(const uiCompetitionLobbyData_s* data, uint32_t judge) {
  const int32_t index = static_cast<int32_t>(judge) - kCompetitionLobbyFirstJudge;
  if (index < 0 || index >= static_cast<int32_t>(kCompetitionLobbyJudges)) {
    return nullptr;
  }
  return &data->judges[static_cast<uint32_t>(index)];
}

}  // namespace

float uiCompetitionLobbyDataGetWheelSeconds(const uiCompetitionLobbyData_s* data) {
  return data->wheelSeconds;
}

uint32_t uiCompetitionLobbyDataGetTypeHasTweak(const uiCompetitionLobbyData_s* data, uint32_t type) {
  return data->types[type].hasTweak;
}

uint32_t uiCompetitionLobbyDataGetTypeTweakLowest(const uiCompetitionLobbyData_s* data, uint32_t type) {
  return data->types[type].tweakLowest;
}

uint32_t uiCompetitionLobbyDataGetTypeTweakHighest(const uiCompetitionLobbyData_s* data, uint32_t type) {
  return data->types[type].tweakHighest;
}

uint32_t uiCompetitionLobbyDataGetShowTweak(const uiCompetitionLobbyData_s* data) {
  return data->types[kTypeShow].tweakLowest;
}

const uint8_t* uiCompetitionLobbyDataGetImage(const uiCompetitionLobbyData_s* data, uiCompetitionLobbyImage_e image) {
  return data->images[image];
}

const char* uiCompetitionLobbyDataGetLocText(const uiCompetitionLobbyData_s* data) {
  return data->locText.c_str();
}

const uiCompetitionHolder_s* uiCompetitionLobbyDataGetHolder(const uiCompetitionLobbyData_s* data, uint32_t index) {
  return &data->holders[index];
}

const uiCompetitionRandomConfig_s* uiCompetitionLobbyDataGetRandomConfig(const uiCompetitionLobbyData_s* data) {
  return &data->randomConfig;
}

const char* uiCompetitionLobbyDataGetJudgeTextAid(const uiCompetitionLobbyData_s* data, uint32_t judge) {
  const uiCompetitionJudge_s* record = JudgeOf(data, judge);
  return record != nullptr ? record->textAid.c_str() : "";
}

const uint8_t* uiCompetitionLobbyDataGetJudgeTagGroupAid(const uiCompetitionLobbyData_s* data, uint32_t judge) {
  static constexpr uint8_t kNoAid[8] = {};
  const uiCompetitionJudge_s* record = JudgeOf(data, judge);
  return record != nullptr ? record->tagGroupAid : kNoAid;
}

const float* CompetitionLobbyGetPlacePoints(const uiCompetitionLobby_s* lobby) {
  return lobby->data->placePoints;
}

const char* CompetitionLobbyGetJudgeTexts(const uiCompetitionLobby_s* lobby, uint32_t tag) {
  return uiCompetitionLobbyDataGetJudgeTextAid(lobby->data, tag);
}

const uint8_t* CompetitionLobbyGetRoundJudgeTagGroupAid(const uiCompetitionLobby_s* lobby, int32_t index) {
  return uiCompetitionLobbyDataGetJudgeTagGroupAid(lobby->data, static_cast<uint32_t>(index + kCompetitionLobbyFirstJudge));
}

}  // namespace detip::native::ui
