// game_event_character_table, native: the table of the characters' lines, built from its asset in line id order.

#include "game/game_event/game_event_character/game_event_character_table.h"

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/game_event/game_event_types.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::game_event {

namespace {

using game::gameEventCharacterLine_s;
using game::gameEventCharacterTableRow_s;

// A row's asset id, copied when the asset row has one.
void CopyAid(uint8_t* dst, const uint8_t* src) {
  if (asset::LoadAid(src) != 0) {
    std::memcpy(dst, src, 8);
  }
}

}  // namespace

// gameEventCharacterTableInit(aid): a cleared table of 270 rows filled from the asset aid (a
// gameEventCharacterTable_s): the asset's rows are taken in order while their line ids count up from 0, others
// skipped, until the table is full. The asset is closed again.
void* gameEventCharacterTableInit(const uint8_t* aid) {
  constexpr uint32_t kTableSize = game::kGameEventCharacterLines * sizeof(gameEventCharacterLine_s);
  auto* table = static_cast<gameEventCharacterLine_s*>(gl::glMemAlloc(kTableSize));
  gl::glMemGetAllocSize(table);
  std::memset(table, 0, kTableSize);
  const auto* const data = static_cast<const game::gameEventCharacterTable_s*>(asset::assetManOpen_821D1CD0(aid));
  if (data == nullptr) {
    return table;
  }
  gameEventCharacterLine_s* dst = table;
  uint32_t rows = 0;
  for (const gameEventCharacterTableRow_s& src : data->rows) {
    if (rows >= game::kGameEventCharacterLines) {
      break;
    }
    if (src.lineId != rows) {
      continue;
    }
    dst->pip = src.pip;
    dst->alwaysShow = src.alwaysShow;
    dst->eventArg = src.eventArg;
    CopyAid(dst->aid, src.aid);
    CopyAid(dst->aidList, src.aidList);
    dst->doneStat = src.doneStat;
    dst->firstTimeStat = src.firstTimeStat;
    dst->setStat = src.setStat;
    dst->clearStat = src.clearStat;
    dst->disabled = src.disabled;
    ++rows;
    ++dst;
  }
  asset::assetManCloseData(data);
  return table;
}
DETIP_NATIVE(sub_824C9988, gameEventCharacterTableInit);

}  // namespace detip::native::game_event
