// bif_watermeter_ida, native: a plant's water level set. Retail 0x822BEB40, never decompiled in stage 1
// game/bif/bif_watermeter.cpp, so converted straight from the IDB.

#include "game/bif/bif_watermeter_ida.h"

#include "core/native.h"
#include "game/game_event/game_event_send.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::bif {

namespace {

// The character table's gardener (383) and his lines for a plant drying (129) and drowning (131), and the danger
// levels the owner is told: drying (1) and drowning (2).
constexpr uint32_t kCharacterGardener = 383;
constexpr uint32_t kLineDrying = 129;
constexpr uint32_t kLineDrowning = 131;
constexpr uint32_t kDangerDry = 1;
constexpr uint32_t kDangerWet = 2;

}  // namespace

// bifWatermeterSetLevel(watermeter, level): the level set (no higher than the spec's top level) and the one before it
// kept. A level that falls from the good band (above levels[2], up to levels[3]) into the dry one (above levels[1], up
// to levels[2]) has the gardener say so (when character events are on) and tells the owner it is drying; one that
// rises from the good band into the wet one (above levels[3], up to levels[4]) the same for drowning.
void bifWatermeterSetLevel(bifWatermeter_s* watermeter, float level) {
  const float top = watermeter->spec.levels[6];
  const float previous = watermeter->level;
  watermeter->level = level;
  watermeter->prevLevel = previous;
  if (level > top) {
    watermeter->level = top;
  }
  const float before = watermeter->prevLevel;
  const float good = watermeter->spec.levels[2];
  const float wet = watermeter->spec.levels[4];
  const float high = watermeter->spec.levels[3];
  const bool wasGood = before > good && !(before > high);
  if (wasGood) {
    const float now = watermeter->level;
    const float dry = watermeter->spec.levels[1];
    if (now > dry && !(now > good)) {
      if (game::gameGetMatureEventsOn() != 0) {
        game::gameEventSendCharacterFromTable(kCharacterGardener, kLineDrying, watermeter->owner, watermeter->owner, nullptr, 1);
      }
      support::supportPinataMsg_Send_WaterMeterInDangerLevels(watermeter->owner, kDangerDry);
      return;
    }
  }
  if (!wasGood) {
    return;
  }
  const float now = watermeter->level;
  if (!(now > high) || now > wet) {
    return;
  }
  if (game::gameGetMatureEventsOn() != 0) {
    game::gameEventSendCharacterFromTable(kCharacterGardener, kLineDrowning, watermeter->owner, nullptr, nullptr, 1);
  }
  support::supportPinataMsg_Send_WaterMeterInDangerLevels(watermeter->owner, kDangerWet);
}
DETIP_NATIVE(sub_822BEB40, bifWatermeterSetLevel);

}  // namespace detip::native::bif
